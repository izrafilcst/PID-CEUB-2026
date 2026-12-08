#include <unity.h>
#include "strategy/RaceAttempt.h"

void setUp() {}
void tearDown() {}

static RaceAction advance(RaceAttempt& attempt, int steps, bool mark = false,
                          bool valid = true, bool crossing = false, float millimeters = 1.0f) {
    RaceAction action{};
    for (int i = 0; i < steps; ++i) {
        action = attempt.update({2000, millimeters, millimeters * 500.0f,
                                 valid, crossing, mark, millimeters != 0.0f});
    }
    return action;
}

static RaceAction passMark(RaceAttempt& attempt) {
    advance(attempt, 19, true);
    return advance(attempt, 20);
}

static void leaveStart(RaceAttempt& attempt) {
    advance(attempt, 50);
    TEST_ASSERT_EQUAL_INT(RacePhase::ClearStart, passMark(attempt).phase);
    TEST_ASSERT_EQUAL_INT(RacePhase::Following, advance(attempt, 180).phase);
}

void test_first_mark_and_its_duplicates_do_not_finish() {
    RaceAttempt attempt;
    attempt.start();
    advance(attempt, 20);
    TEST_ASSERT_EQUAL_INT(RacePhase::ClearStart, passMark(attempt).phase);
    TEST_ASSERT_EQUAL_INT(RacePhase::ClearStart, passMark(attempt).phase);
    TEST_ASSERT_EQUAL_INT(RacePhase::Following, advance(attempt, 180).phase);
}

void test_crossing_and_stationary_marker_cannot_finish() {
    RaceAttempt attempt;
    attempt.start();
    leaveStart(attempt);
    advance(attempt, 19, true, false, true);
    TEST_ASSERT_EQUAL_INT(RacePhase::Following, advance(attempt, 1).phase);
    advance(attempt, 19, true, true, false, 0.0f);
    TEST_ASSERT_EQUAL_INT(RacePhase::Following, advance(attempt, 1).phase);
}

void test_a_crossing_in_the_trailing_clearance_rejects_the_marker() {
    RaceAttempt attempt;
    attempt.start();
    leaveStart(attempt);
    advance(attempt, 19, true);
    TEST_ASSERT_EQUAL_INT(RacePhase::Following, advance(attempt, 1).phase);
    advance(attempt, 19, false, false, true);
    TEST_ASSERT_EQUAL_INT(RacePhase::Following, advance(attempt, 30).phase);
}

void test_stalled_odometry_in_following_ends_the_attempt() {
    RaceAttempt attempt;
    attempt.start();
    leaveStart(attempt);
    const RaceAction stuck = advance(attempt, 700, false, true, false, 0.0f);
    TEST_ASSERT_EQUAL_INT(RacePhase::Fault, stuck.phase);
    TEST_ASSERT_TRUE(stuck.stop);
}

void test_measured_course_budget_rejects_a_later_lap() {
    RaceAttempt attempt;
    RaceGeometry geometry;
    geometry.maxLapMm = 350.0f;
    attempt.start(geometry);
    leaveStart(attempt);
    TEST_ASSERT_EQUAL_INT(RacePhase::Fault, advance(attempt, 200).phase);
}

void test_missing_start_and_old_samples_stop_the_attempt() {
    RaceAttempt attempt;
    attempt.start();
    TEST_ASSERT_EQUAL_INT(RacePhase::Fault, advance(attempt, 801).phase);
    attempt.start();
    const RaceAction stale = attempt.update({12000, 1.0f, 80.0f, true, false, false, true});
    TEST_ASSERT_EQUAL_INT(RacePhase::Fault, stale.phase);
    TEST_ASSERT_TRUE(stale.stop);
}

void test_ambiguous_line_is_limited_by_time_or_distance() {
    RaceAttempt attempt;
    attempt.start();
    leaveStart(attempt);
    const RaceAction unclear = advance(attempt, 1, false, false, false, 0.1f);
    TEST_ASSERT_LESS_THAN(250.0f, unclear.speedLimitMmS);
    TEST_ASSERT_EQUAL_INT(RacePhase::Fault, advance(attempt, 75, false, false, false, 0.1f).phase);
    attempt.start();
    leaveStart(attempt);
    TEST_ASSERT_EQUAL_INT(RacePhase::Fault, advance(attempt, 28, false, false, false, 2).phase);
}

void test_confirmed_finish_brakes_and_requires_two_stationary_seconds() {
    RaceAttempt attempt;
    attempt.start();
    leaveStart(attempt);
    TEST_ASSERT_EQUAL_INT(RacePhase::Approach, passMark(attempt).phase);
    RaceAction action{};
    for (int i = 0; i < 800; ++i) {
        action = advance(attempt, 1);
        if (action.phase == RacePhase::Hold) break;
    }
    TEST_ASSERT_EQUAL_INT(RacePhase::Hold, action.phase);
    TEST_ASSERT_TRUE(action.stop);
    TEST_ASSERT_EQUAL_INT(RacePhase::Hold, advance(attempt, 999, false, true, false, 0).phase);
    TEST_ASSERT_EQUAL_INT(RacePhase::Hold, advance(attempt, 1).phase);
    TEST_ASSERT_EQUAL_INT(RacePhase::Hold, advance(attempt, 999, false, true, false, 0).phase);
    TEST_ASSERT_EQUAL_INT(RacePhase::Done, advance(attempt, 1, false, true, false, 0).phase);
    TEST_ASSERT_TRUE(advance(attempt, 1, true).stop);
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_first_mark_and_its_duplicates_do_not_finish);
    RUN_TEST(test_crossing_and_stationary_marker_cannot_finish);
    RUN_TEST(test_a_crossing_in_the_trailing_clearance_rejects_the_marker);
    RUN_TEST(test_stalled_odometry_in_following_ends_the_attempt);
    RUN_TEST(test_measured_course_budget_rejects_a_later_lap);
    RUN_TEST(test_missing_start_and_old_samples_stop_the_attempt);
    RUN_TEST(test_ambiguous_line_is_limited_by_time_or_distance);
    RUN_TEST(test_confirmed_finish_brakes_and_requires_two_stationary_seconds);
    return UNITY_END();
}
