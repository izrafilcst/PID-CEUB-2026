#include "strategy/TrackModel.h"

#if __has_include("config/TrackWeights.h")
#include "config/TrackWeights.h"
#include <algorithm>
#include <cmath>

namespace {
namespace weights = TrackWeights;
static_assert(weights::FEATURE_VERSION == 1);
static_assert(weights::INPUT_COUNT == 24 && weights::HIDDEN_COUNT == 8 &&
              weights::LABEL_COUNT == 4);

TrackPrediction predict(const float* current, const float* previous, int frameSize) {
    float hidden[weights::HIDDEN_COUNT];
    for (int unit = 0; unit < weights::HIDDEN_COUNT; ++unit) {
        float activation = weights::HIDDEN_BIAS[unit];
        for (int i = 0; i < frameSize; ++i) {
            activation += current[i] * weights::HIDDEN_WEIGHTS[unit][i];
        }
        for (int i = 0; i < frameSize; ++i) {
            activation += previous[i] * weights::HIDDEN_WEIGHTS[unit][i + frameSize];
        }
        hidden[unit] = std::max(0.0f, activation);
    }

    float logits[weights::LABEL_COUNT];
    int best = 0;
    for (int label = 0; label < weights::LABEL_COUNT; ++label) {
        float logit = weights::OUTPUT_BIAS[label];
        for (int unit = 0; unit < weights::HIDDEN_COUNT; ++unit) {
            logit += hidden[unit] * weights::OUTPUT_WEIGHTS[label][unit];
        }
        logits[label] = logit;
        if (logit > logits[best]) best = label;
    }

    float total = 0.0f;
    for (const float logit : logits) {
        total += std::exp(logit - logits[best]);
    }
    return {static_cast<uint8_t>(best), static_cast<uint8_t>(100.0f / total + 0.5f)};
}
} // namespace
#endif

void TrackModel::reset() {
    _hasPrevious = false;
}

TrackPrediction TrackModel::update(const uint16_t* sensors, int16_t rpmL, int16_t rpmR,
                                   int16_t errorTenthsMm, uint8_t confidencePct) {
#if __has_include("config/TrackWeights.h")
    // Feature v1: current frame first, previous frame second. Match normalize() in the trainer.
    float current[FRAME_SIZE];
    for (int i = 0; i < 8; ++i) {
        current[i] = std::min<int>(sensors[i], 1000) / 1000.0f;
    }
    current[8] = std::clamp<int>(rpmL, -2000, 2000) / 2000.0f;
    current[9] = std::clamp<int>(rpmR, -2000, 2000) / 2000.0f;
    current[10] = std::clamp<int>(errorTenthsMm, -1000, 1000) / 1000.0f;
    current[11] = std::min<int>(confidencePct, 100) / 100.0f;

    const TrackPrediction prediction = _hasPrevious
        ? predict(current, _previous, FRAME_SIZE) : TrackPrediction{};
    std::copy_n(current, FRAME_SIZE, _previous);
    _hasPrevious = true;
    return prediction;
#else
    (void)sensors;
    (void)rpmL;
    (void)rpmR;
    (void)errorTenthsMm;
    (void)confidencePct;
    return {};
#endif
}
