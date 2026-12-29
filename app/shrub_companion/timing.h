// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <stdbool.h>
#include <stdint.h>

#define MIDI_CLOCK_TIMEOUT_MS 1500U
#define DOUBLE_CLICK_MS 350U

typedef struct {
    bool seen;
    uint32_t last;
    uint32_t window_start;
    unsigned intervals;
    unsigned bpm;
    unsigned pulses;
} MidiClock;

static inline void midi_clock_expire(MidiClock* clock, uint32_t now) {
    if(clock->seen && (uint32_t)(now - clock->last) > MIDI_CLOCK_TIMEOUT_MS) {
        *clock = (MidiClock){0};
    }
}

static inline bool midi_clock_pulse(MidiClock* clock, uint32_t now, bool automatic, unsigned bars) {
    midi_clock_expire(clock, now);
    if(!clock->seen) {
        clock->seen = true;
        clock->window_start = now;
        clock->intervals = 0;
    } else if(++clock->intervals >= 24) {
        uint32_t elapsed = now - clock->window_start;
        unsigned measured = elapsed ? (60000U + elapsed / 2) / elapsed : 0;
        clock->bpm = measured >= 20 && measured <= 300 ? measured : 0;
        clock->window_start = now;
        clock->intervals = 0;
    }
    clock->last = now;
    if(!automatic) clock->pulses = 0;
    else if(++clock->pulses >= bars * 96U) {
        clock->pulses = 0;
        return true;
    }
    return false;
}

static inline uint32_t chord_duration_ms(unsigned bpm, unsigned bars) {
    return (240000U * bars) / bpm;
}

static inline bool deadline_reached(uint32_t now, uint32_t deadline) {
    return (int32_t)(now - deadline) >= 0;
}

typedef struct {
    bool pending;
    uint32_t first;
} ClickState;

typedef enum { ClickNone, ClickSingle, ClickDouble } ClickResult;

static inline ClickResult click_update(ClickState* click, uint32_t now, bool pressed) {
    if(click->pending && (uint32_t)(now - click->first) > DOUBLE_CLICK_MS) {
        click->pending = pressed;
        if(pressed) click->first = now;
        return ClickSingle;
    }
    if(pressed && click->pending) {
        click->pending = false;
        return ClickDouble;
    }
    if(pressed) {
        click->pending = true;
        click->first = now;
    }
    return ClickNone;
}
