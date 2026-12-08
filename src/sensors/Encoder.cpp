// src/sensors/Encoder.cpp
#include "sensors/Encoder.h"

#ifndef NATIVE_BUILD
#include <Arduino.h>
#ifdef LFR_ESP32S3
#include <driver/pcnt.h>
#endif
#endif

// Out-of-class definition required for GCC < 9 when the static constexpr
// array is odr-used (address taken / passed to linker) — C++17 §9.4.2.
// GCC 9+ treats in-class static constexpr as implicitly inline (C++17 rule)
// and emits -Wredundant-decls when the out-of-class definition is present.
// Arduino-ESP32 toolchain is GCC 8.4 → required; native host (GCC 11+) → skip.
#if defined(__GNUC__) && (__GNUC__ < 9)
constexpr int8_t Encoder::QUAD_TABLE[16];
#endif

Encoder::Encoder(uint8_t pinA, uint8_t pinB, uint8_t unit)
    : _pinA(pinA), _pinB(pinB), _unit(unit),
      _count(0), _lastReadCount(0), _lastState(0), _lastDir(0) {}

bool Encoder::ready() const {
#ifdef NATIVE_BUILD
    return true;
#else
    return _started;
#endif
}

int32_t Encoder::getCount() const {
#ifndef NATIVE_BUILD
    portENTER_CRITICAL(&_mux);
#ifdef LFR_ESP32S3
    _samplePcnt();
#endif
#endif
    uint32_t snap = _count;
#ifndef NATIVE_BUILD
    portEXIT_CRITICAL(&_mux);
#endif
    // Cast unsigned→signed preserva o padrão de bits; -4 ↔ 0xFFFFFFFC.
    return static_cast<int32_t>(snap);
}

int32_t Encoder::getDelta() {
#ifndef NATIVE_BUILD
    portENTER_CRITICAL(&_mux);
#ifdef LFR_ESP32S3
    _samplePcnt();
#endif
#endif
    uint32_t curr = _count;
    // Subtração unsigned é well-defined (wrap modular). O cast para signed
    // dá o delta correto enquanto |delta| < 2^31 — milhões de pulsos.
    int32_t delta = static_cast<int32_t>(curr - _lastReadCount);
    _lastReadCount = curr;
#ifndef NATIVE_BUILD
    portEXIT_CRITICAL(&_mux);
#endif
    return delta;
}

void Encoder::reset() {
#ifndef NATIVE_BUILD
    portENTER_CRITICAL(&_mux);
#ifdef LFR_ESP32S3
    if (_started && pcnt_counter_clear(static_cast<pcnt_unit_t>(_unit)) != ESP_OK) {
        _started = false;
    }
    _previousPcnt = 0;
#endif
#endif
    _count = 0;
    _lastReadCount = 0;
    _lastState = 0;
    _lastDir = 0;
#ifndef NATIVE_BUILD
    portEXIT_CRITICAL(&_mux);
#endif
}

int8_t Encoder::getDirection() const {
#ifdef LFR_ESP32S3
    // A direção do PCNT representa a última amostra com movimento.
    getCount();
#endif
    return _lastDir;
}

#ifndef NATIVE_BUILD
// IRAM_ATTR previne flash-cache stalls (~20–200 µs) se o cache miss
// acontecer durante a ISR — crítico no loop de 2 ms do PID.
void IRAM_ATTR Encoder::_applyTransition(uint8_t newState) {
#else
void Encoder::_applyTransition(uint8_t newState) {
#endif
    uint8_t prev = _lastState & 0x3;
    uint8_t curr = newState   & 0x3;
    int8_t delta = QUAD_TABLE[(curr << 2) | prev];
    if (delta != 0) {
        // _count é uint32_t — unsigned overflow é well-defined (wrap).
        _count += static_cast<uint32_t>(delta);
        _lastDir = delta;
    }
    _lastState = curr;
}

#ifdef NATIVE_BUILD

void Encoder::begin() {
    _count = 0;
    _lastReadCount = 0;
    _lastDir = 0;
    _lastState = 0;  // assume estado inicial 00 (ambos baixos)
}

void Encoder::_simulatePulse(bool a, bool b) {
    uint8_t newState = (a ? 0x2 : 0x0) | (b ? 0x1 : 0x0);
    _applyTransition(newState);
}

#elif defined(LFR_ESP32S3)

void Encoder::begin() {
    _started = false;
    const auto unit = static_cast<pcnt_unit_t>(_unit);
    pinMode(_pinA, INPUT_PULLUP);
    pinMode(_pinB, INPUT_PULLUP);

    pcnt_config_t channel{};
    channel.unit = unit;
    channel.counter_h_lim = encoder_detail::PCNT_LIMIT;
    channel.counter_l_lim = -encoder_detail::PCNT_LIMIT;
    channel.lctrl_mode = PCNT_MODE_KEEP;
    channel.hctrl_mode = PCNT_MODE_REVERSE;
    channel.channel = PCNT_CHANNEL_0;
    channel.pulse_gpio_num = _pinA;
    channel.ctrl_gpio_num = _pinB;
    channel.pos_mode = PCNT_COUNT_DEC;
    channel.neg_mode = PCNT_COUNT_INC;
    if (pcnt_unit_config(&channel) != ESP_OK) return;
    if (pcnt_counter_pause(unit) != ESP_OK) return;

    channel.channel = PCNT_CHANNEL_1;
    channel.pulse_gpio_num = _pinB;
    channel.ctrl_gpio_num = _pinA;
    channel.pos_mode = PCNT_COUNT_INC;
    channel.neg_mode = PCNT_COUNT_DEC;
    if (pcnt_unit_config(&channel) != ESP_OK) return;
    // 80 ciclos APB rejeitam pulsos de aproximadamente 1 µs.
    if (pcnt_set_filter_value(unit, 80) != ESP_OK || pcnt_filter_enable(unit) != ESP_OK) return;
    reset();
    if (pcnt_counter_clear(unit) != ESP_OK) return;
    _started = pcnt_counter_resume(unit) == ESP_OK;
}

void Encoder::_samplePcnt() const {
    if (!_started) return;
    int16_t count = 0;
    if (pcnt_get_counter_value(static_cast<pcnt_unit_t>(_unit), &count) != ESP_OK) {
        _started = false;
        return;
    }
    const int32_t delta = encoder_detail::pcntDelta(count, _previousPcnt);
    _previousPcnt = count;
    _count += static_cast<uint32_t>(delta);
    if (delta != 0) _lastDir = delta < 0 ? -1 : 1;
}

#else  // ESP32 clássico

// GPIO 34–39 são input-only e não têm pull-up interno: pull-up externo de 10 kΩ obrigatório.
// Os demais pinos de encoder (18/19, esquerdo) usam o pull-up interno (F-24).
static uint8_t encoderPinMode(uint8_t pin) {
    return pin >= 34 ? INPUT : INPUT_PULLUP;
}

void Encoder::begin() {
    // Idempotência: detach any previous attachment before re-attaching
    if (_started) {
        detachInterrupt(digitalPinToInterrupt(_pinA));
        detachInterrupt(digitalPinToInterrupt(_pinB));
    }
    pinMode(_pinA, encoderPinMode(_pinA));
    pinMode(_pinB, encoderPinMode(_pinB));
    _lastState  = (digitalRead(_pinA) ? 0x2 : 0x0)
                | (digitalRead(_pinB) ? 0x1 : 0x0);
    _count = 0;
    _lastReadCount = 0;
    _lastDir = 0;
    // Uma única ISR de trampolim faz pollread dos 2 pinos em ambas as bordas
    attachInterruptArg(digitalPinToInterrupt(_pinA), _isrTrampoline, this, CHANGE);
    attachInterruptArg(digitalPinToInterrupt(_pinB), _isrTrampoline, this, CHANGE);
    _started = true;
}

void IRAM_ATTR Encoder::_isrTrampoline(void* ctx) {
    Encoder* self = static_cast<Encoder*>(ctx);
    uint8_t newState = (digitalRead(self->_pinA) ? 0x2 : 0x0)
                     | (digitalRead(self->_pinB) ? 0x1 : 0x0);
    self->_applyTransition(newState);
}

#endif  // NATIVE_BUILD
