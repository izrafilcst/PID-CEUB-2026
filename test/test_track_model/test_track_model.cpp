#include <unity.h>
#include "strategy/TrackModel.h"

namespace {
constexpr uint16_t CENTERED[8] = {0, 0, 200, 950, 950, 200, 0, 0};
}

void setUp() {}
void tearDown() {}

void test_model_waits_for_a_complete_window_after_construction_or_reset() {
    TrackModel model;
    const TrackPrediction first = model.update(CENTERED, 280, 290, 20, 95);
    TEST_ASSERT_EQUAL_UINT8(255, first.label);
    TEST_ASSERT_EQUAL_UINT8(0, first.confidencePct);

    model.update(CENTERED, 282, 288, 18, 96);
    model.reset();
    const TrackPrediction afterReset = model.update(CENTERED, 278, 291, 24, 95);
    TEST_ASSERT_EQUAL_UINT8(255, afterReset.label);
    TEST_ASSERT_EQUAL_UINT8(0, afterReset.confidencePct);
}

#if !__has_include("config/TrackWeights.h")
void test_model_without_weights_keeps_reporting_an_unknown_label() {
    TrackModel model;
    for (int sample = 0; sample < 4; ++sample) {
        const TrackPrediction prediction = model.update(CENTERED, 300, 270, 30, 90);
        TEST_ASSERT_EQUAL_UINT8(255, prediction.label);
        TEST_ASSERT_EQUAL_UINT8(0, prediction.confidencePct);
    }
}
#endif

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_model_waits_for_a_complete_window_after_construction_or_reset);
#if !__has_include("config/TrackWeights.h")
    RUN_TEST(test_model_without_weights_keeps_reporting_an_unknown_label);
#endif
    return UNITY_END();
}
