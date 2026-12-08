#include "strategy/RaceAttempt.h"
#include <algorithm>
#include <cmath>

namespace {
constexpr float ZONE_MM = 1000.0f;
constexpr float BODY_MARGIN_MM = 30.0f;
constexpr float START_LIMIT_MM = 800.0f;     // QTR alinhado dentro da zona, ~500 mm antes da partida
constexpr float START_CLEAR_MM = 120.0f;
constexpr float SEEK_SPEED_MM_S = 350.0f;
constexpr float UNCLEAR_SPEED_MM_S = 200.0f;
constexpr float CROSSING_SPEED_MM_S = 420.0f;
constexpr float UNCLEAR_DISTANCE_MM = 55.0f;
constexpr uint32_t UNCLEAR_US = 150000;
constexpr uint32_t HOLD_US = 2000000;
constexpr uint32_t MAX_DT_US = 10000;
constexpr float MIN_MARK_MM = 8.0f;        // largura nominal 19 mm menos efeitos de óptica/histerese
constexpr float MAX_MARK_MM = 32.0f;
constexpr float MARK_CLEAR_MM = 20.0f;
constexpr float BRAKE_MARGIN_MM = 35.0f;   // reserva para detecção e atuação
constexpr float STOP_TOLERANCE_MM = 16.0f;
constexpr float REVERSE_TOLERANCE_MM = 0.5f;
constexpr float MAX_SAMPLE_TRAVEL_MM = 20.0f;
constexpr uint32_t PHASE_TIMEOUT_MS = 5000;
constexpr uint32_t ATTEMPT_TIMEOUT_MS = 300000;
constexpr uint32_t PROGRESS_TIMEOUT_MS = 1200;
constexpr float PROGRESS_CHECK_MM = 6.0f;

bool validGeometry(const RaceGeometry& g) {
    return std::isfinite(g.sensorAheadMm) && g.sensorAheadMm > 0.0f &&
           std::isfinite(g.brakeMmS2) && g.brakeMmS2 > 0.0f &&
           std::isfinite(g.maxLapMm) && g.maxLapMm > 0.0f &&
           g.frontMm >= g.sensorAheadMm && g.rearMm >= 0.0f &&
           g.frontMm + g.rearMm + 2.0f * BODY_MARGIN_MM < ZONE_MM;
}
}

void RaceAttempt::start(const RaceGeometry& geometry) {
    *this = RaceAttempt{};
    _geometry = geometry;
    if (validGeometry(geometry)) _phase = RacePhase::SeekStart;
}

bool RaceAttempt::_finishPulse(const RaceSample& sample) {
    if (sample.crossing || !sample.lineValid || sample.advanceMm < -REVERSE_TOLERANCE_MM) {
        _onMark = false;
        _markPending = false;
        _markWidth = 0.0f;
        return false;
    }
    if (sample.rightMark) {
        _markPending = false;
        if (!_onMark) {
            _onMark = true;
            _markWidth = 0.0f;
            _markStartMs = _clockMs;
        }
        _markWidth += sample.advanceMm;
        return false;
    }
    if (_onMark) {
        _onMark = false;
        _markPending = _markWidth >= MIN_MARK_MM && _markWidth <= MAX_MARK_MM;
        _afterMarkMm = 0.0f;
        _markEndMs = _clockMs;
    }
    if (!_markPending) return false;
    _afterMarkMm += sample.advanceMm;
    if (_afterMarkMm < MARK_CLEAR_MM) return false;
    _markPending = false;
    return true;
}

RaceAction RaceAttempt::_result(float limit) const {
    const bool stop = _phase == RacePhase::Hold || _phase == RacePhase::Done ||
                      _phase == RacePhase::Fault;
    return {_phase, stop ? 0.0f : limit, stop, _lapMs};
}

RaceAction RaceAttempt::update(const RaceSample& sample) {
    if (_phase == RacePhase::Done || _phase == RacePhase::Fault) return _result(0.0f);
    if (sample.dtUs == 0 || sample.dtUs > MAX_DT_US || !std::isfinite(sample.advanceMm) ||
        std::fabs(sample.advanceMm) > MAX_SAMPLE_TRAVEL_MM || !std::isfinite(sample.speedMmS)) {
        _phase = RacePhase::Fault;
        return _result(0.0f);
    }
    const uint32_t totalUs = _remainingUs + sample.dtUs;
    _clockMs += totalUs / 1000;
    _remainingUs = totalUs % 1000;

    _progress += sample.advanceMm;
    if (!sample.lineValid) {
        _unclearUs += sample.dtUs;
        _unclearDistance += std::fabs(sample.advanceMm);
    } else {
        _unclearUs = 0;
        _unclearDistance = 0.0f;
    }
    if (_unclearUs >= UNCLEAR_US || _unclearDistance >= UNCLEAR_DISTANCE_MM ||
        _clockMs >= ATTEMPT_TIMEOUT_MS) {
        _phase = RacePhase::Fault;
        return _result(0.0f);
    }

    const float firstSafe = _geometry.rearMm + BODY_MARGIN_MM;
    const float lastSafe = ZONE_MM - _geometry.frontMm - BODY_MARGIN_MM;
    const float target = (firstSafe + lastSafe) * 0.5f;
    const float approachLimit = std::sqrt(2.0f * _geometry.brakeMmS2 *
        std::max(0.0f, target + _geometry.sensorAheadMm - BRAKE_MARGIN_MM - MARK_CLEAR_MM));
    float limit = approachLimit;

    switch (_phase) {
        case RacePhase::SeekStart:
            limit = std::min(limit, SEEK_SPEED_MM_S);
            if (!sample.lineValid) limit = 0.0f;
            if (_finishPulse(sample)) {
                _launchMs = _markStartMs + (_markEndMs - _markStartMs) / 2;
                _launchProgress = _progress - _afterMarkMm - _markWidth * 0.5f;
                _sinceStartMark = _progress;
                _phase = RacePhase::ClearStart;
            } else if (_progress > START_LIMIT_MM || _clockMs >= PHASE_TIMEOUT_MS) {
                _phase = RacePhase::Fault;
            }
            break;
        case RacePhase::ClearStart:
            limit = std::min(limit, SEEK_SPEED_MM_S);
            if (sample.rightMark || sample.crossing || !sample.lineValid) _sinceStartMark = _progress;
            if (_progress - _sinceStartMark >= START_CLEAR_MM) {
                _phase = RacePhase::Following;
                _progressCheckpoint = _progress;
                _progressCheckpointMs = _clockMs;
            } else if (_clockMs - _launchMs >= PHASE_TIMEOUT_MS) {
                _phase = RacePhase::Fault;
            }
            break;
        case RacePhase::Following:
            if (_progress - _launchProgress > _geometry.maxLapMm) {
                _phase = RacePhase::Fault;
            } else if (_finishPulse(sample)) {
                _finishPosition = _markWidth * 0.5f + _afterMarkMm - _geometry.sensorAheadMm;
                const uint32_t finishMs = _markStartMs + (_markEndMs - _markStartMs) / 2;
                _lapMs = finishMs - _launchMs;
                _phase = RacePhase::Approach;
                _approachMs = _clockMs;
                limit = std::min(limit, SEEK_SPEED_MM_S);
            }
            break;
        case RacePhase::Approach: {
            _finishPosition += sample.advanceMm;
            const float remaining = target - _finishPosition;
            if (_finishPosition > lastSafe || _clockMs - _approachMs >= PHASE_TIMEOUT_MS) {
                _phase = RacePhase::Fault;
            } else if (remaining <= STOP_TOLERANCE_MM ||
                       (_finishPosition >= firstSafe && std::fabs(sample.speedMmS) < 40.0f)) {
                _phase = RacePhase::Hold;
            } else {
                limit = std::sqrt(2.0f * _geometry.brakeMmS2 *
                                  std::max(0.0f, remaining - STOP_TOLERANCE_MM));
            }
            break;
        }
        case RacePhase::Hold:
            _finishPosition += sample.advanceMm;
            if (_finishPosition < firstSafe || _finishPosition > lastSafe ||
                _clockMs - _approachMs >= PHASE_TIMEOUT_MS + HOLD_US / 1000) {
                _phase = RacePhase::Fault;
                break;
            }
            if (!sample.wheelsMoving && sample.lineValid) {
                _holdUs += sample.dtUs;
                if (_holdUs >= HOLD_US) _phase = RacePhase::Done;
            } else {
                _holdUs = 0;
            }
            break;
        case RacePhase::Done:
        case RacePhase::Fault:
            break;
    }

    if (_phase == RacePhase::Following || _phase == RacePhase::Approach) {
        if (_progress - _progressCheckpoint >= PROGRESS_CHECK_MM) {
            _progressCheckpoint = _progress;
            _progressCheckpointMs = _clockMs;
        } else if (_clockMs - _progressCheckpointMs >= PROGRESS_TIMEOUT_MS) {
            _phase = RacePhase::Fault;
        }
    }
    if (!sample.lineValid) {
        limit = std::min(limit, sample.crossing ? CROSSING_SPEED_MM_S : UNCLEAR_SPEED_MM_S);
    }
    return _result(limit);
}
