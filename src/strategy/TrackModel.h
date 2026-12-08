#pragma once

#include <stdint.h>

struct TrackPrediction {
    uint8_t label = 255;        ///< 0 straight, 1 wide, 2 tight, 3 crossing, 255 unavailable.
    uint8_t confidencePct = 0;  ///< Highest softmax score rounded to a percent.
};

/** Optional, diagnostic-only inference over two consecutive capture samples. */
class TrackModel {
public:
    /** Clears the capture window after a new attempt or stream gap. */
    void reset();

    /** Reads eight normalized channels in capture order, from 0 to 1000. */
    TrackPrediction update(const uint16_t* sensors, int16_t rpmL, int16_t rpmR,
                           int16_t errorTenthsMm, uint8_t confidencePct);

private:
    static constexpr int FRAME_SIZE = 12;
    float _previous[FRAME_SIZE]{};
    bool _hasPrevious = false;
};
