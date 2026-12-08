#include "comm/RaceTrace.h"
#include <cstdio>

bool formatRaceTraceRow(char* output, size_t capacity, const RaceTraceFrame& f) {
    const int result = std::snprintf(
        output, capacity,
        "%lu,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%d,%d,%d,%d,%d,%d,%d,%u,%u,%u,%u,%u,%u\n",
        static_cast<unsigned long>(f.timeUs), f.periodUs, f.execUs,
        f.sensor[0], f.sensor[1], f.sensor[2], f.sensor[3],
        f.sensor[4], f.sensor[5], f.sensor[6], f.sensor[7],
        f.ticksL, f.ticksR, f.rpmL, f.rpmR, f.dutyA, f.dutyB, f.errorTenthsMm,
        f.vbatMv, f.confidencePct, f.phase, f.flags, f.modelLabel, f.modelConfidencePct);
    return result >= 0 && static_cast<size_t>(result) < capacity;
}

bool RaceTrace::configure(RaceTraceFrame* buffer, uint32_t capacity) {
    if (_buffer || !buffer || capacity == 0) return false;
    _buffer = buffer;
    _capacity = capacity;
    return true;
}

bool RaceTrace::start() {
    if (!_buffer) return false;

    uint8_t state = _state.load(std::memory_order_relaxed);
    if (state != IDLE && state != READY) return false;
    if (!_state.compare_exchange_strong(state, CAPTURING, std::memory_order_acquire,
                                        std::memory_order_relaxed)) return false;

    // O CAS reserva a escrita antes de descartar a captura anterior.
    _count = 0;
    _dropped = 0;
    return true;
}

bool RaceTrace::capture(const RaceTraceFrame& frame) {
    if (_state.load(std::memory_order_relaxed) != CAPTURING) return false;
    if (_count == _capacity) {
        if (_dropped < UINT32_MAX) ++_dropped;
        return false;
    }
    _buffer[_count] = frame;
    ++_count;
    return true;
}

void RaceTrace::finish() {
    if (_state.load(std::memory_order_relaxed) == CAPTURING) {
        // Publica quadros e contadores juntos para beginExport().
        _state.store(READY, std::memory_order_release);
    }
}

bool RaceTrace::beginExport() {
    uint8_t state = READY;
    return _state.compare_exchange_strong(state, EXPORTING, std::memory_order_acquire,
                                          std::memory_order_relaxed);
}

void RaceTrace::endExport() {
    if (_state.load(std::memory_order_relaxed) == EXPORTING) {
        // A próxima captura só pode gravar depois de todas as leituras desta exportação.
        _state.store(READY, std::memory_order_release);
    }
}

bool RaceTrace::exporting() const {
    return _state.load(std::memory_order_acquire) == EXPORTING;
}

uint32_t RaceTrace::count() const {
    return exporting() ? _count : 0;
}

uint32_t RaceTrace::dropped() const {
    return exporting() ? _dropped : 0;
}

const RaceTraceFrame* RaceTrace::data() const {
    return exporting() ? _buffer : nullptr;
}
