#include "strategy/ControlLoop.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include "config.h"
#include "control/Mixer.h"

ControlLoop::ControlLoop(Calibration& cal, int pwmMax, bool raceEnabled)
    : _cal(cal),
      _outer(1.0f, 0.0f, 0.0f, -1.0f, 1.0f),
      _innerL(0.0f, 0.0f, 0.0f, -1.0f, 1.0f),
      _innerR(0.0f, 0.0f, 0.0f, -1.0f, 1.0f),
      _line(cal, _outer),
      _cascade(_innerL, _innerR),
      _output(pwmMax),
      _cfg(robotcfg::factoryConfig()),
      _pwmMax(pwmMax),
      _raceEnabled(raceEnabled && cal.count() == 8) {
    applyConfig(_cfg);
}

void ControlLoop::applyConfig(const RobotConfig& cfg) {
    _cfg = cfg;
    _cal.setWhiteLine(cfg.hw.pol == 1);
    _line.setSensorOrderInverted(cfg.hw.sinv == 1);
    if (_raceEnabled) _line.useTrackGeometry(cfg.hw.barOffset);
    _outer.setTunings(cfg.tune.kp, cfg.tune.ki, cfg.tune.kd);
    _outer.setDerivativeFilter(cfg.tune.dlp);
    _cascade.setInnerGains(cfg.tune.kpv, cfg.tune.kiv, cfg.tune.kdv);
    _speed.setParams(cfg.tune.vmin, cfg.tune.vmax, cfg.tune.thr, cfg.tune.acc);
}

void ControlLoop::start(const int* raw, float rpmL, float rpmR) {
    _previousError = _line.peekError(raw);
    _line.reset(_previousError);
    _speed.reset(0.0f);
    _cascade.reset(_signed(rpmL, _cfg.hw.einvL), _signed(rpmR, _cfg.hw.einvR));
    _lostUs = 0;
    _encStallUs = 0;
    _raceStallUs[0] = _raceStallUs[1] = 0;
    _errorRate = 0.0f;
    _previousBase = 0.0f;
    if (_raceEnabled) {
        _race.start({_cfg.hw.barAhead, _cfg.hw.frontMm, _cfg.hw.rearMm,
                     _cfg.hw.decMmS2, _cfg.hw.lapMax});
    }
}

bool ControlLoop::_encoderStalled(const ControlInputs& in, const MotorDuties& d) const {
    if (_cfg.tune.mode != 1) return false;
    // duties vêm por canal do TB6612: com swap, o canal A é a roda direita
    const int a = std::abs(d.a);
    const int b = std::abs(d.b);
    const int dutyL = _cfg.hw.swap ? b : a;
    const int dutyR = _cfg.hw.swap ? a : b;
    const float dutyMin = ENC_FAULT_DUTY * static_cast<float>(_pwmMax);
    const float rpmMin = ENC_FAULT_RPM_FRAC * _cfg.tune.rpmMax;
    const bool left = static_cast<float>(dutyL) >= dutyMin && std::fabs(in.rpmL) < rpmMin;
    const bool right = static_cast<float>(dutyR) >= dutyMin && std::fabs(in.rpmR) < rpmMin;
    return left || right;
}

ControlOutputs ControlLoop::step(const ControlInputs& in) {
    ControlOutputs out;
    const float dt = (std::isfinite(in.dtS) && in.dtS > 0.0f) ? in.dtS : 0.0f;

    const LineReading r = _line.update(in.raw, dt);
    out.error = r.error;
    out.u = r.u;
    out.lost = r.lost;

    const uint32_t dtUs = static_cast<uint32_t>(std::lround(std::min(dt, 5.0f) * 1e6f));
    float predictedError = std::fabs(r.error);
    float speedLimit = 1.0f;
    if (_raceEnabled) {
        constexpr float PI = 3.14159265f;
        const float circumference = _cfg.hw.wheelMm * PI;
        const float travelL = _signed(static_cast<float>(in.deltaL), _cfg.hw.einvL) / _cfg.hw.pprL;
        const float travelR = _signed(static_cast<float>(in.deltaR), _cfg.hw.einvR) / _cfg.hw.pprR;
        const float rpmL = _signed(in.rpmL, _cfg.hw.einvL);
        const float rpmR = _signed(in.rpmR, _cfg.hw.einvR);
        const float speed = (rpmL + rpmR) * circumference / 120.0f;
        const RaceAction action = _race.update({
            dtUs, (travelL + travelR) * circumference * 0.5f, speed, r.track.lineValid,
            r.track.crossing, r.track.rightMark, in.deltaL != 0 || in.deltaR != 0
        });
        out.racePhase = action.phase;
        out.confidence = r.track.confidence;
        out.errorMm = r.track.errorMm;
        out.crossing = r.track.crossing;
        out.rightMark = r.track.rightMark;
        out.speedLimitMmS = action.speedLimitMmS;
        out.lapMs = action.lapMs;
        if (action.stop || action.speedLimitMmS <= 0.0f || speed > action.speedLimitMmS) {
            _previousBase = 0.0f;
            _speed.reset(0.0f);
            return out;
        }
        speedLimit = action.speedLimitMmS / (_cfg.tune.rpmMax * circumference / 60.0f);
        if (r.track.lineValid && dt > 0.0f) {
            const float rate = (r.error - _previousError) / dt;
            _errorRate += (rate - _errorRate) * dt / (0.025f + dt);
            predictedError = std::max(predictedError, std::fabs(r.error + _errorRate * 0.025f));
        } else {
            _errorRate = 0.0f;
        }
        _previousError = r.error;
        if (r.track.confidence < 0.50f) speedLimit *= 0.75f;
        if (!r.track.crossing && r.lost) speedLimit *= 0.70f;
    } else {
        // Tempo de linha perdida em µs inteiros, para a referência clássica.
        _lostUs = r.lost ? _lostUs + dtUs : 0;
        out.lostTimeout = _lostUs >= static_cast<uint32_t>(_cfg.tune.lostMs) * 1000u;
    }

    out.base = _speed.step(r.lost ? 1.0f : predictedError, dt);
    if (_raceEnabled) {
        out.base = std::min({out.base, speedLimit, _previousBase + _cfg.tune.acc * dt});
        _previousBase = out.base;
    }

    if (_cfg.tune.mode == 0) {
        mixSteering(out.base, r.u, out.uL, out.uR);
    } else {
        const WheelCommand wc = _cascade.compute(
            out.base, r.u, _cfg.tune.rpmMax,
            _signed(in.rpmL, _cfg.hw.einvL), _signed(in.rpmR, _cfg.hw.einvR), dt);
        out.uL = wc.uL;
        out.uR = wc.uR;
        out.spL = wc.spL;
        out.spR = wc.spR;
    }

    constexpr float MOTOR_RATED_V = 6.0f;
    out.duties = _output.compute(out.uL, out.uR, in.vbat, _cfg.hw, _cfg.tune,
                                 _raceEnabled ? MOTOR_RATED_V : 0.0f);

    constexpr uint32_t stallLimitUs = static_cast<uint32_t>(ENC_FAULT_MS) * 1000u;
    if (_raceEnabled) {
        const bool swapped = _cfg.hw.swap != 0;
        const int duty[] = {swapped ? out.duties.b : out.duties.a,
                            swapped ? out.duties.a : out.duties.b};
        const int32_t steps[] = {in.deltaL, in.deltaR};
        const float driveThreshold = 0.18f * _pwmMax;
        for (unsigned i = 0; i < 2; ++i) {
            if (steps[i] != 0 || std::abs(duty[i]) < driveThreshold) _raceStallUs[i] = 0;
            else _raceStallUs[i] += dtUs;
            out.encoderFault |= _raceStallUs[i] >= stallLimitUs;
        }
    } else {
        _encStallUs = _encoderStalled(in, out.duties) ? _encStallUs + dtUs : 0;
        out.encoderFault = _encStallUs >= stallLimitUs;
    }
    return out;
}
