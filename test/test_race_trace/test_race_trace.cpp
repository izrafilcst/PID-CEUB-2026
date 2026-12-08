#include <atomic>
#include <thread>
#include <unity.h>
#include "comm/RaceTrace.h"

void setUp() {}
void tearDown() {}

void test_race_trace_publishes_a_finished_capture() {
    RaceTraceFrame buffer[2];
    RaceTrace trace;
    TEST_ASSERT_TRUE(trace.configure(buffer, 2));
    TEST_ASSERT_FALSE(trace.beginExport());
    TEST_ASSERT_TRUE(trace.start());

    RaceTraceFrame frame{};
    frame.timeUs = 4567;
    frame.sensor[7] = 999;
    frame.ticksL = -12;
    frame.errorTenthsMm = -80;
    frame.modelConfidencePct = 85;
    TEST_ASSERT_TRUE(trace.capture(frame));
    TEST_ASSERT_FALSE(trace.beginExport());
    TEST_ASSERT_FALSE(trace.exporting());
    TEST_ASSERT_NULL(trace.data());
    TEST_ASSERT_EQUAL_UINT32(0, trace.count());
    TEST_ASSERT_EQUAL_UINT32(0, trace.dropped());

    trace.finish();
    TEST_ASSERT_NULL(trace.data());
    TEST_ASSERT_TRUE(trace.beginExport());
    TEST_ASSERT_TRUE(trace.exporting());
    TEST_ASSERT_EQUAL_UINT32(1, trace.count());
    TEST_ASSERT_EQUAL_UINT32(0, trace.dropped());
    const RaceTraceFrame* data = trace.data();
    TEST_ASSERT_EQUAL_PTR(buffer, data);
    TEST_ASSERT_EQUAL_UINT32(4567, data[0].timeUs);
    TEST_ASSERT_EQUAL_UINT16(999, data[0].sensor[7]);
    TEST_ASSERT_EQUAL_INT16(-12, data[0].ticksL);
    TEST_ASSERT_EQUAL_INT16(-80, data[0].errorTenthsMm);
    TEST_ASSERT_EQUAL_UINT8(85, data[0].modelConfidencePct);

    trace.endExport();
    TEST_ASSERT_FALSE(trace.exporting());
    TEST_ASSERT_NULL(trace.data());
    TEST_ASSERT_EQUAL_UINT32(0, trace.count());
}

void test_race_trace_preserves_the_active_export() {
    RaceTraceFrame buffer[2];
    RaceTrace trace;
    TEST_ASSERT_TRUE(trace.configure(buffer, 2));
    TEST_ASSERT_TRUE(trace.start());
    RaceTraceFrame frame{};
    frame.timeUs = 2000;
    TEST_ASSERT_TRUE(trace.capture(frame));
    trace.finish();
    TEST_ASSERT_TRUE(trace.beginExport());

    TEST_ASSERT_FALSE(trace.start());
    TEST_ASSERT_FALSE(trace.beginExport());
    frame.timeUs = 4000;
    TEST_ASSERT_FALSE(trace.capture(frame));
    trace.finish();
    TEST_ASSERT_TRUE(trace.exporting());
    TEST_ASSERT_EQUAL_UINT32(1, trace.count());
    TEST_ASSERT_EQUAL_UINT32(2000, trace.data()[0].timeUs);

    trace.endExport();
    TEST_ASSERT_TRUE(trace.beginExport());
    TEST_ASSERT_EQUAL_UINT32(2000, trace.data()[0].timeUs);
    trace.endExport();
}

void test_race_trace_overflow_preserves_the_first_frames() {
    RaceTraceFrame buffer[3]{};
    buffer[2].timeUs = 9999;
    RaceTrace trace;
    TEST_ASSERT_TRUE(trace.configure(buffer, 2));
    TEST_ASSERT_TRUE(trace.start());
    for (uint32_t timeUs = 1; timeUs <= 4; ++timeUs) {
        RaceTraceFrame frame{};
        frame.timeUs = timeUs;
        TEST_ASSERT_EQUAL(timeUs <= 2, trace.capture(frame));
    }
    trace.finish();

    TEST_ASSERT_TRUE(trace.beginExport());
    TEST_ASSERT_EQUAL_UINT32(2, trace.count());
    TEST_ASSERT_EQUAL_UINT32(2, trace.dropped());
    TEST_ASSERT_EQUAL_UINT32(1, trace.data()[0].timeUs);
    TEST_ASSERT_EQUAL_UINT32(2, trace.data()[1].timeUs);
    TEST_ASSERT_EQUAL_UINT32(9999, buffer[2].timeUs);
    trace.endExport();
}

void test_race_trace_new_attempt_resets_count_and_overflow() {
    RaceTraceFrame buffer[1];
    RaceTrace trace;
    TEST_ASSERT_TRUE(trace.configure(buffer, 1));
    TEST_ASSERT_TRUE(trace.start());
    RaceTraceFrame frame{};
    frame.timeUs = 1000;
    TEST_ASSERT_TRUE(trace.capture(frame));
    TEST_ASSERT_FALSE(trace.capture(frame));
    trace.finish();

    TEST_ASSERT_TRUE(trace.start());
    TEST_ASSERT_FALSE(trace.start());
    frame.timeUs = 3000;
    TEST_ASSERT_TRUE(trace.capture(frame));
    trace.finish();
    TEST_ASSERT_TRUE(trace.beginExport());
    TEST_ASSERT_EQUAL_UINT32(1, trace.count());
    TEST_ASSERT_EQUAL_UINT32(0, trace.dropped());
    TEST_ASSERT_EQUAL_UINT32(3000, trace.data()[0].timeUs);
    trace.endExport();
}

void test_race_trace_disables_capture_without_storage() {
    RaceTrace trace;
    RaceTraceFrame buffer[1];
    TEST_ASSERT_FALSE(trace.configure(nullptr, 5));
    TEST_ASSERT_FALSE(trace.configure(buffer, 0));
    TEST_ASSERT_FALSE(trace.start());
    TEST_ASSERT_FALSE(trace.capture(RaceTraceFrame{}));
    trace.finish();
    TEST_ASSERT_FALSE(trace.beginExport());
    TEST_ASSERT_NULL(trace.data());

    TEST_ASSERT_TRUE(trace.configure(buffer, 1));
    RaceTraceFrame replacement[2];
    TEST_ASSERT_FALSE(trace.configure(replacement, 2));
    TEST_ASSERT_TRUE(trace.start());
    TEST_ASSERT_TRUE(trace.capture(RaceTraceFrame{}));
    trace.finish();
    TEST_ASSERT_TRUE(trace.beginExport());
    TEST_ASSERT_EQUAL_PTR(buffer, trace.data());
    trace.endExport();
}

void test_race_trace_capture_and_export_compete_for_the_same_buffer() {
    RaceTraceFrame buffer[1];
    RaceTrace trace;
    TEST_ASSERT_TRUE(trace.configure(buffer, 1));
    for (int i = 0; i < 32; ++i) {
        TEST_ASSERT_TRUE(trace.start());
        trace.finish();

        std::atomic<bool> consumerWaiting{false};
        std::atomic<bool> go{false};
        bool exporting = false;
        std::thread consumer([&] {
            consumerWaiting.store(true, std::memory_order_release);
            while (!go.load(std::memory_order_acquire)) std::this_thread::yield();
            exporting = trace.beginExport();
        });
        while (!consumerWaiting.load(std::memory_order_acquire)) std::this_thread::yield();
        go.store(true, std::memory_order_release);
        const bool capturing = trace.start();
        consumer.join();

        TEST_ASSERT_NOT_EQUAL(capturing, exporting);
        if (capturing) {
            trace.finish();
        } else {
            trace.endExport();
        }
    }
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_race_trace_publishes_a_finished_capture);
    RUN_TEST(test_race_trace_preserves_the_active_export);
    RUN_TEST(test_race_trace_overflow_preserves_the_first_frames);
    RUN_TEST(test_race_trace_new_attempt_resets_count_and_overflow);
    RUN_TEST(test_race_trace_disables_capture_without_storage);
    RUN_TEST(test_race_trace_capture_and_export_compete_for_the_same_buffer);
    return UNITY_END();
}
