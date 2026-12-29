// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <stdint.h>

#define SCALE_COUNT 5
#define PATTERN_COUNT 6
#define CHORD_COUNT 4

static const char* const scale_names[SCALE_COUNT] = {"Major", "Minor", "Harm minor", "Dorian", "Lydian"};
static const char* const pattern_names[PATTERN_COUNT] = {"Classic", "Flow", "Lift", "Drift", "Horizon", "Descent"};
static const char* const pitch_names[12] = {
    "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
static const uint8_t scale_steps[SCALE_COUNT][7] = {
    {0, 2, 4, 5, 7, 9, 11},
    {0, 2, 3, 5, 7, 8, 10},
    {0, 2, 3, 5, 7, 8, 11},
    {0, 2, 3, 5, 7, 9, 10},
    {0, 2, 4, 6, 7, 9, 11},
};
static const uint8_t pattern_lengths[PATTERN_COUNT] = {4, 4, 4, 2, 2, 3};
static const uint8_t patterns[PATTERN_COUNT][CHORD_COUNT] = {
    {0, 3, 4, 0},
    {0, 4, 5, 3},
    {5, 3, 0, 4},
    {0, 3},
    {0, 1},
    {0, 6, 5},
};

static inline void chord_notes(unsigned key, unsigned scale, unsigned pattern,
                               unsigned position, unsigned open, uint8_t notes[3]) {
    unsigned degree = patterns[pattern][position];
    for(unsigned i = 0; i < 3; ++i) {
        unsigned index = degree + i * 2;
        notes[i] = 48 + key + scale_steps[scale][index % 7] + 12 * (index / 7);
    }
    if(open) notes[0] -= 12;
}

static inline const char* chord_quality(const uint8_t notes[3]) {
    unsigned third = (notes[1] - notes[0]) % 12;
    unsigned fifth = (notes[2] - notes[0]) % 12;
    if(third == 3 && fifth == 6) return "dim";
    if(third == 4 && fifth == 8) return "aug";
    return third == 3 ? "m" : "";
}

#define CHORD_VOICES 5
#define COLOR_COUNT 4
static const char* const color_names[COLOR_COUNT] = {"Triad", "Sus2", "Sus4", "Add9"};

static inline void chord_render(unsigned key, unsigned scale, unsigned pattern,
                                unsigned position, unsigned open, unsigned color,
                                unsigned bass, uint8_t notes[CHORD_VOICES]) {
    uint8_t triad[3];
    chord_notes(key, scale, pattern, position, open, triad);
    unsigned root = triad[0] + (open ? 12 : 0);
    if(color == 1 || color == 2) {
        triad[1] = root + (color == 1 ? 2 : 5);
        triad[2] = root + 7;
    }
    unsigned count = 0;
    if(bass) notes[count++] = 36 + key;
    for(unsigned i = 0; i < 3; ++i) {
        if(count == 0 || notes[count - 1] != triad[i]) notes[count++] = triad[i];
    }
    if(color == 3) notes[count++] = root + 14;
    while(count < CHORD_VOICES) notes[count++] = 0;
}
