#include <unity.h>
#include "strategy/TrackObservation.h"

namespace {
constexpr int CENTERED[8] = {850, 1000, 500, 0, 0, 0, 0, 0};
constexpr int CENTERED_WITH_MARK[8] = {850, 1000, 500, 0, 0, 0, 1000, 1000};
constexpr int DARK[8] = {0, 0, 0, 0, 0, 0, 0, 0};
}

void setUp() {}
void tearDown() {}

void test_track_observation_centers_error_on_the_car() {
    TrackObservation track(25.0f);
    const TrackReading reading = track.update(CENTERED);
    TEST_ASSERT_TRUE(reading.lineValid);
    TEST_ASSERT_FLOAT_WITHIN(0.5f, 0.0f, reading.errorMm);
    TEST_ASSERT_TRUE(reading.confidence > 0.5f);
}

void test_track_observation_resolves_the_direction_at_both_margins() {
    TrackObservation track(25.0f);
    const int leftEdge[8] = {1000, 0, 0, 0, 0, 0, 0, 0};
    const TrackReading left = track.update(leftEdge);
    TEST_ASSERT_TRUE(left.lineValid);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, -8.3375f, left.errorMm);

    const TrackReading center = track.update(CENTERED);
    TEST_ASSERT_TRUE(center.confidence > left.confidence);

    const int stepsRight[][8] = {
        {0, 1000, 1000, 0, 0, 0, 0, 0},
        {0, 0, 1000, 1000, 0, 0, 0, 0},
        {0, 0, 0, 1000, 1000, 0, 0, 0},
        {0, 0, 0, 0, 1000, 1000, 0, 0},
        {0, 0, 0, 0, 0, 1000, 1000, 0},
        {0, 0, 0, 0, 0, 0, 1000, 1000},
    };
    TrackReading right = center;
    for (const auto& step : stepsRight) {
        const TrackReading next = track.update(step);
        TEST_ASSERT_TRUE(next.lineValid);
        TEST_ASSERT_TRUE(next.errorMm > right.errorMm);
        right = next;
    }
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 53.575f, right.errorMm);
    TEST_ASSERT_FALSE(right.rightMark);
}

void test_track_observation_excludes_a_right_mark_from_the_line_centroid() {
    TrackObservation track(25.0f);
    const TrackReading line = track.update(CENTERED);
    const TrackReading marked = track.update(CENTERED_WITH_MARK);
    TEST_ASSERT_TRUE(marked.lineValid);
    TEST_ASSERT_TRUE(marked.rightMark);
    TEST_ASSERT_FALSE(marked.crossing);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, line.errorMm, marked.errorMm);
}

void test_track_observation_requires_recent_stable_line_for_right_mark() {
    TrackObservation track(25.0f);
    const TrackReading first = track.update(CENTERED_WITH_MARK);
    TEST_ASSERT_TRUE(first.lineValid);
    TEST_ASSERT_FALSE(first.rightMark);
    TEST_ASSERT_TRUE(track.update(CENTERED_WITH_MARK).rightMark);
    track.update(DARK);
    TEST_ASSERT_FALSE(track.update(CENTERED_WITH_MARK).rightMark);
}

void test_track_observation_checks_mark_clearance_from_the_measured_line() {
    TrackObservation centered(25.0f);
    centered.update(CENTERED);
    const int markOnChannelSix[8] = {850, 1000, 500, 0, 0, 0, 1000, 0};
    TEST_ASSERT_TRUE(centered.update(markOnChannelSix).rightMark);

    TrackObservation shifted(25.0f);
    const int rightLine[8] = {0, 850, 1000, 500, 0, 0, 0, 0};
    shifted.update(rightLine);
    const int tooClose[8] = {0, 850, 1000, 500, 0, 0, 1000, 0};
    const TrackReading reading = shifted.update(tooClose);
    TEST_ASSERT_TRUE(reading.lineValid);
    TEST_ASSERT_FALSE(reading.rightMark);
}

void test_track_observation_requires_dark_clearance_for_right_mark() {
    TrackObservation track(25.0f);
    const int grayGap[8] = {850, 1000, 500, 0, 220, 0, 1000, 1000};
    track.update(CENTERED);
    const TrackReading reading = track.update(grayGap);
    TEST_ASSERT_TRUE(reading.lineValid);
    TEST_ASSERT_FALSE(reading.rightMark);
}

void test_track_observation_applies_order_inversion_to_both_clusters() {
    TrackObservation track(25.0f);
    const int reversedLine[8] = {0, 0, 0, 0, 0, 500, 1000, 850};
    const int reversedMark[8] = {1000, 1000, 0, 0, 0, 500, 1000, 850};
    track.update(reversedLine, true);
    const TrackReading reading = track.update(reversedMark, true);
    TEST_ASSERT_TRUE(reading.lineValid);
    TEST_ASSERT_TRUE(reading.rightMark);
    TEST_ASSERT_FLOAT_WITHIN(0.5f, 0.0f, reading.errorMm);
}

void test_track_observation_freezes_line_position_at_crossing() {
    TrackObservation track(25.0f);
    const int shifted[8] = {0, 900, 1000, 400, 0, 0, 0, 0};
    const TrackReading line = track.update(shifted);
    TEST_ASSERT_TRUE(line.lineValid);

    const int crossing[8] = {1000, 1000, 1000, 1000, 1000, 1000, 1000, 1000};
    const TrackReading reading = track.update(crossing);
    TEST_ASSERT_TRUE(reading.crossing);
    TEST_ASSERT_FALSE(reading.lineValid);
    TEST_ASSERT_FALSE(reading.rightMark);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, line.errorMm, reading.errorMm);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 0.0f, reading.confidence);
}

void test_track_observation_rejects_wide_group_even_with_separate_right_group() {
    TrackObservation track(25.0f);
    const int wide[8] = {800, 1000, 1000, 800, 0, 0, 1000, 1000};
    track.update(CENTERED);
    const TrackReading reading = track.update(wide);
    TEST_ASSERT_TRUE(reading.crossing);
    TEST_ASSERT_FALSE(reading.lineValid);
    TEST_ASSERT_FALSE(reading.rightMark);
}

void test_track_observation_preserves_line_with_soft_optical_edges() {
    TrackObservation track(0.0f);
    const int softEdges[8] = {20, 30, 300, 900, 900, 300, 30, 20};
    const TrackReading reading = track.update(softEdges);
    TEST_ASSERT_TRUE(reading.lineValid);
    TEST_ASSERT_FALSE(reading.crossing);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 0.0f, reading.errorMm);
}

void test_track_observation_rejects_an_isolated_right_mark() {
    TrackObservation track(25.0f);
    const int markOnly[8] = {0, 0, 0, 0, 0, 0, 1000, 1000};
    const TrackReading first = track.update(markOnly);
    TEST_ASSERT_FALSE(first.lineValid);
    TEST_ASSERT_FALSE(first.rightMark);

    const TrackReading line = track.update(CENTERED);
    TEST_ASSERT_TRUE(line.lineValid);
    const TrackReading isolated = track.update(markOnly);
    TEST_ASSERT_FALSE(isolated.lineValid);
    TEST_ASSERT_FALSE(isolated.rightMark);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, line.errorMm, isolated.errorMm);
}

void test_track_observation_rejects_an_abrupt_jump_and_reacquires_nearby() {
    TrackObservation track(25.0f);
    const int rightLine[8] = {0, 850, 1000, 500, 0, 0, 0, 0};
    const int jump[8] = {0, 0, 0, 0, 1000, 1000, 0, 0};
    const TrackReading previous = track.update(rightLine);
    TEST_ASSERT_TRUE(previous.lineValid);
    TEST_ASSERT_FALSE(track.update(DARK).lineValid);
    const TrackReading ambiguous = track.update(jump);
    TEST_ASSERT_FALSE(ambiguous.lineValid);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, previous.errorMm, ambiguous.errorMm);
    const TrackReading recovered = track.update(CENTERED);
    TEST_ASSERT_TRUE(recovered.lineValid);
    TEST_ASSERT_FLOAT_WITHIN(0.5f, 0.0f, recovered.errorMm);
}

void test_track_observation_rejects_equally_plausible_line_groups() {
    TrackObservation track(0.0f);
    const int centered[8] = {0, 0, 0, 900, 900, 0, 0, 0};
    const int split[8] = {0, 0, 1000, 0, 0, 1000, 0, 0};
    TEST_ASSERT_TRUE(track.update(centered).lineValid);
    const TrackReading reading = track.update(split);
    TEST_ASSERT_FALSE(reading.lineValid);
    TEST_ASSERT_FALSE(reading.rightMark);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 0.0f, reading.errorMm);
}

void test_track_observation_reset_clears_held_position() {
    TrackObservation track(25.0f);
    const int rightLine[8] = {0, 0, 1000, 1000, 0, 0, 0, 0};
    const TrackReading line = track.update(rightLine);
    TEST_ASSERT_TRUE(line.lineValid);
    TEST_ASSERT_TRUE(line.errorMm > 10.0f);
    track.reset();
    const TrackReading reading = track.update(DARK);
    TEST_ASSERT_FALSE(reading.lineValid);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 0.0f, reading.errorMm);
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_track_observation_centers_error_on_the_car);
    RUN_TEST(test_track_observation_resolves_the_direction_at_both_margins);
    RUN_TEST(test_track_observation_excludes_a_right_mark_from_the_line_centroid);
    RUN_TEST(test_track_observation_requires_recent_stable_line_for_right_mark);
    RUN_TEST(test_track_observation_checks_mark_clearance_from_the_measured_line);
    RUN_TEST(test_track_observation_requires_dark_clearance_for_right_mark);
    RUN_TEST(test_track_observation_applies_order_inversion_to_both_clusters);
    RUN_TEST(test_track_observation_freezes_line_position_at_crossing);
    RUN_TEST(test_track_observation_rejects_wide_group_even_with_separate_right_group);
    RUN_TEST(test_track_observation_preserves_line_with_soft_optical_edges);
    RUN_TEST(test_track_observation_rejects_an_isolated_right_mark);
    RUN_TEST(test_track_observation_rejects_an_abrupt_jump_and_reacquires_nearby);
    RUN_TEST(test_track_observation_rejects_equally_plausible_line_groups);
    RUN_TEST(test_track_observation_reset_clears_held_position);
    return UNITY_END();
}
