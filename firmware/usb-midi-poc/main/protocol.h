// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#define CHORD_SIZE 5

typedef struct {
    uint8_t phase;
    uint8_t pending[CHORD_SIZE];
    uint8_t notes[CHORD_SIZE];
    bool playing;
    uint32_t last_ms;
} ChordState;

static inline void chord_receive(ChordState* state, uint8_t byte, uint32_t now_ms) {
    if(byte == 0xA7) {
        state->phase = 1;
    } else if(state->phase >= 1 && state->phase <= CHORD_SIZE &&
              ((byte >= 36 && byte <= 96 &&
                (state->phase == 1 ||
                 (state->pending[state->phase - 2] != 0 && byte > state->pending[state->phase - 2]))) ||
               (byte == 0 && state->phase >= 4))) {
        state->pending[state->phase - 1] = byte;
        ++state->phase;
    } else {
        if(state->phase == CHORD_SIZE + 1 && byte <= 1) {
            memcpy(state->notes, state->pending, CHORD_SIZE);
            state->playing = byte == 1;
            state->last_ms = now_ms;
        }
        state->phase = 0;
    }
}

static inline bool chord_playing(const ChordState* state, uint32_t now_ms) {
    return state->playing && (uint32_t)(now_ms - state->last_ms) < 500;
}

static inline bool chord_contains(const uint8_t notes[CHORD_SIZE], uint8_t note) {
    for(unsigned i = 0; i < CHORD_SIZE; ++i) if(notes[i] == note) return true;
    return false;
}

/* Compute one transition at a time; commit it only after USB accepts it. */
static inline bool chord_next(const bool active[128], const ChordState* state,
                              bool playing, bool clear, uint8_t* note, bool* on) {
    for(unsigned i = 0; i < 128; ++i) {
        if(active[i] && (clear || !playing || !chord_contains(state->notes, i))) {
            *note = i;
            *on = false;
            return true;
        }
    }
    if(clear || !playing) return false;
    for(unsigned i = 0; i < CHORD_SIZE; ++i) {
        if(state->notes[i] && !active[state->notes[i]]) {
            *note = state->notes[i];
            *on = true;
            return true;
        }
    }
    return false;
}
