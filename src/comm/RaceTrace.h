#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>

/** One control-cycle sample in fixed-width units. */
struct RaceTraceFrame {
    uint32_t timeUs;
    uint16_t periodUs;
    uint16_t execUs;
    uint16_t sensor[8];
    int16_t ticksL;
    int16_t ticksR;
    int16_t rpmL;
    int16_t rpmR;
    int16_t dutyA;
    int16_t dutyB;
    int16_t errorTenthsMm;
    uint16_t vbatMv;
    uint8_t confidencePct;
    uint8_t phase;
    uint8_t flags;
    uint8_t modelLabel;
    uint8_t modelConfidencePct;
};

inline constexpr char RACE_TRACE_COLUMNS[] =
    "timeUs,periodUs,execUs,s0,s1,s2,s3,s4,s5,s6,s7,ticksL,ticksR,rpmL,rpmR,"
    "dutyA,dutyB,errorTenthsMm,vbatMv,confidencePct,phase,flags,modelLabel,modelConfidencePct";

bool formatRaceTraceRow(char* output, size_t capacity, const RaceTraceFrame& f);

/** Fixed storage for one attempt, shared by a single producer and a single consumer. */
class RaceTrace {
public:
    /** Attach caller-owned storage once before starting either task. */
    bool configure(RaceTraceFrame* buffer, uint32_t capacity);

    /** Claim storage for a new attempt, replacing any completed trace. Producer only. */
    bool start();
    /** Copy one sample if there is room in the active capture. Producer only. */
    bool capture(const RaceTraceFrame& frame);
    /** Publish the active attempt for export. Producer only. */
    void finish();

    /** Claim a completed trace for read-only access. Consumer only. */
    bool beginExport();
    /** Release the trace, which remains available until the next start. Consumer only. */
    void endExport();
    /** Snapshot of export state. Ownership is acquired by start or beginExport. */
    bool exporting() const;

    /** Only the owning consumer may read these between beginExport and endExport.
     *  Outside an export they return 0, 0 and nullptr, respectively.
     */
    uint32_t count() const;
    uint32_t dropped() const;
    const RaceTraceFrame* data() const;

private:
    enum State : uint8_t { IDLE, CAPTURING, READY, EXPORTING };

    std::atomic<uint8_t> _state{IDLE};
    RaceTraceFrame* _buffer = nullptr;
    uint32_t _capacity = 0;
    uint32_t _count = 0;
    uint32_t _dropped = 0;
};
