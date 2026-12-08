#include "strategy/LineFollower.h"
#include <algorithm>

LineFollower::LineFollower(Calibration& cal, PIDController& pid)
    : _cal(cal), _pid(pid),
      _positionMax((cal.count() - 1) * Calibration::POSITION_SCALE / 2.0f) {}

void LineFollower::useTrackGeometry(float offsetMm) {
    if (_cal.count() != 8) return;
    if (!_useTrack || offsetMm != _trackOffset) {
        _track = TrackObservation(offsetMm);
        _trackOffset = offsetMm;
        _useTrack = true;
    }
}

float LineFollower::_errorFrom(const int* rawSensors, bool& lost) {
    _cal.normalize(rawSensors, _normalized);
    const float position = _cal.weightedPosition(_normalized);
    lost = _cal.isLineLost();
    if (lost) {
        if (_lastValidError > 0.0f) return 1.0f;
        if (_lastValidError < 0.0f) return -1.0f;
        return 0.0f;
    }
    float e = (_positionMax > 0.0f) ? position / _positionMax : 0.0f;
    if (_sensorInvert) e = -e;
    e = std::max(-1.0f, std::min(1.0f, e));
    _lastValidError = e;
    return e;
}

LineReading LineFollower::update(const int* rawSensors, float dtS) {
    if (_useTrack) {
        _cal.normalize(rawSensors, _normalized);
        const TrackReading track = _track.update(_normalized, _sensorInvert);
        const float error = std::clamp(track.errorMm / 33.3375f, -1.0f, 1.0f);
        if (!track.lineValid) {
            _trackLost = true;
            return {error, std::clamp(_lastCorrection, -0.3f, 0.3f), true, track};
        }
        if (_trackLost) _pid.reset(error);
        _trackLost = false;
        _lastCorrection = -_pid.compute(0.0f, error, dtS);
        return {error, _lastCorrection, false, track};
    }
    bool lost = false;
    const float e = _errorFrom(rawSensors, lost);
    // Setpoint 0: o PID devolve -kp·e; o sinal é invertido para que u > 0 vire à direita
    const float u = -_pid.compute(0.0f, e, dtS);
    return LineReading{e, u, lost};
}

float LineFollower::peekError(const int* rawSensors) {
    if (_useTrack) {
        _cal.normalize(rawSensors, _normalized);
        TrackObservation initial(_trackOffset);
        return std::clamp(initial.update(_normalized, _sensorInvert).errorMm / 33.3375f, -1.0f, 1.0f);
    }
    bool lost = false;
    return _errorFrom(rawSensors, lost);
}

void LineFollower::reset(float currentError) {
    _pid.reset(currentError);
    _lastValidError = currentError;
    _track.reset();
    _trackLost = false;
    _lastCorrection = 0.0f;
}
