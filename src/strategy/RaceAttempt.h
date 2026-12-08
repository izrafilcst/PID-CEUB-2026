#pragma once
#include <cstdint>

enum class RacePhase : uint8_t { SeekStart, ClearStart, Following, Approach, Hold, Done, Fault };

struct RaceGeometry {
    float sensorAheadMm = 85.0f;
    float frontMm = 100.0f;      ///< eixo → extremidade dianteira
    float rearMm = 80.0f;        ///< eixo → extremidade traseira
    float brakeMmS2 = 650.0f;    ///< estimativa inicial conservadora, medir em pista
    float maxLapMm = 65000.0f;   ///< limite de odometria ajustável ao traçado
};

struct RaceSample {
    uint32_t dtUs = 0;
    float advanceMm = 0.0f;      ///< avanço líquido médio das duas rodas
    float speedMmS = 0.0f;
    bool lineValid = false;
    bool crossing = false;
    bool rightMark = false;
    bool wheelsMoving = false;
};

struct RaceAction {
    RacePhase phase = RacePhase::SeekStart;
    float speedLimitMmS = 0.0f;
    bool stop = true;
    uint32_t lapMs = 0;         ///< estimativa embarcada entre marcas, em ms
};

class RaceAttempt {
public:
    void start(const RaceGeometry& geometry = {});
    RaceAction update(const RaceSample& sample);

private:
    bool _finishPulse(const RaceSample& sample);
    RaceAction _result(float limit) const;

    RaceGeometry _geometry;
    RacePhase _phase = RacePhase::Fault;
    float _progress = 0.0f;
    float _markWidth = 0.0f;
    bool _onMark = false;
    bool _markPending = false;
    float _afterMarkMm = 0.0f;
    float _sinceStartMark = 0.0f;
    float _finishPosition = 0.0f;
    float _unclearDistance = 0.0f;
    uint32_t _unclearUs = 0;
    uint32_t _holdUs = 0;
    uint32_t _clockMs = 0;
    uint32_t _remainingUs = 0;
    uint32_t _markStartMs = 0;
    uint32_t _markEndMs = 0;
    uint32_t _launchMs = 0;
    float _launchProgress = 0.0f;
    float _progressCheckpoint = 0.0f;
    uint32_t _progressCheckpointMs = 0;
    uint32_t _approachMs = 0;
    uint32_t _lapMs = 0;
};
