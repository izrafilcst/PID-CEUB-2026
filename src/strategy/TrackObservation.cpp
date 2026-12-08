#include "strategy/TrackObservation.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace {
constexpr int CHANNEL_COUNT = 8;
constexpr float PITCH_MM = 9.525f;
constexpr int NORM_MAX = 1000;
constexpr int GROUP_MIN = 250;
constexpr int WHITE_MIN = 500;
constexpr int DARK_MAX = 200;
constexpr int MARK_PEAK_MIN = 650;
constexpr float ACQUIRE_RADIUS_MM = 2.5f * PITCH_MM;
constexpr float TRACK_RADIUS_MM = 1.5f * PITCH_MM;
constexpr float STABLE_DELTA_MM = 0.5f * PITCH_MM;

// Figura 2 do regulamento: 40 mm entre a borda da faixa e a marca.
// A margem de amostragem cobre a discretização e a dispersão óptica nas bordas.
constexpr float MARK_CLEARANCE_MM = 40.0f + 19.0f / 2.0f - 0.75f * PITCH_MM;

struct Group {
    int start;
    int end;
    int peak;
    int whiteChannels;
    float errorMm;
};

constexpr float channelPositionMm(float index) {
    return (index - (CHANNEL_COUNT - 1) / 2.0f) * PITCH_MM;
}

Group readGroup(const int* values, int start, float offsetMm) {
    int end = start;
    int sum = 0;
    int weightedSum = 0;
    int peak = 0;
    int whiteChannels = 0;
    while (end < CHANNEL_COUNT && values[end] >= GROUP_MIN) {
        const int value = values[end];
        sum += value;
        weightedSum += value * end;
        peak = std::max(peak, value);
        whiteChannels += value >= WHITE_MIN;
        ++end;
    }
    const float center = static_cast<float>(weightedSum) / sum;
    return {start, end, peak, whiteChannels, channelPositionMm(center) + offsetMm};
}

bool isSeparateRightMark(const int* values, const Group& line, const Group& mark,
                         float offsetMm) {
    const float markEdgeMm = channelPositionMm(mark.start) + offsetMm;
    if (mark.peak < MARK_PEAK_MIN || mark.start - line.end < 2 ||
        markEdgeMm - line.errorMm < MARK_CLEARANCE_MM) {
        return false;
    }
    return std::all_of(values + line.end, values + mark.start,
                       [](int value) { return value <= DARK_MAX; });
}
} // namespace

TrackObservation::TrackObservation(float offsetMm) : _offsetMm(offsetMm) {}

void TrackObservation::reset() {
    _lastLineMm = 0.0f;
    _hasLine = false;
    _previousLineSupported = false;
}

TrackReading TrackObservation::update(const int* normalized, bool inverted) {
    int values[CHANNEL_COUNT];
    for (int i = 0; i < CHANNEL_COUNT; ++i) {
        values[i] = normalized[inverted ? CHANNEL_COUNT - 1 - i : i];
    }

    const float radius = _hasLine ? TRACK_RADIUS_MM : ACQUIRE_RADIUS_MM;
    const bool previousLineSupported = _previousLineSupported;
    _previousLineSupported = false;

    TrackReading reading{_lastLineMm, 0.0f, false, false, false};
    Group line{};
    Group rightmost{};
    int groupCount = 0;
    float nearest = std::numeric_limits<float>::infinity();
    float nextNearest = nearest;
    for (int i = 0; i < CHANNEL_COUNT;) {
        if (values[i] < GROUP_MIN) {
            ++i;
            continue;
        }

        const Group group = readGroup(values, i, _offsetMm);
        i = group.end;
        if (group.whiteChannels == 0) continue;

        // Uma faixa de 19 ± 1 mm cobre até três centros de sensores. Tolera-se
        // uma região de quatro canais ativos se as bordas forem pouco intensas.
        if (group.whiteChannels > 3 || group.end - group.start > 4) {
            reading.crossing = true;
            return reading;
        }

        ++groupCount;
        rightmost = group;
        const float distance = std::fabs(group.errorMm - _lastLineMm);
        if (distance > radius) continue;
        if (distance < nearest) {
            nextNearest = nearest;
            nearest = distance;
            line = group;
        } else {
            nextNearest = std::min(nextNearest, distance);
        }
    }

    if (line.end == 0 || nextNearest - nearest < STABLE_DELTA_MM) return reading;

    const bool clipped = line.start == 0 || line.end == CHANNEL_COUNT;
    reading.errorMm = line.errorMm;
    reading.confidence = static_cast<float>(line.peak) / NORM_MAX;
    if (line.whiteChannels == 1) reading.confidence *= 0.65f;
    if (clipped) reading.confidence *= 0.75f;
    reading.lineValid = true;

    const bool supported = line.peak >= MARK_PEAK_MIN && line.whiteChannels >= 2;
    if (supported && previousLineSupported && nearest <= STABLE_DELTA_MM && groupCount == 2) {
        reading.rightMark = isSeparateRightMark(values, line, rightmost, _offsetMm);
    }

    _lastLineMm = line.errorMm;
    _hasLine = true;
    _previousLineSupported = supported;
    return reading;
}
