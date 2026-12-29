// SPDX-License-Identifier: GPL-3.0-only
#include <assert.h>
#include <string.h>
#include "protocol.h"
#include "chords.h"

static void frame(ChordState* state, const uint8_t notes[CHORD_SIZE], uint8_t playing, uint32_t now) {
    chord_receive(state, 0xA7, now);
    for(unsigned i = 0; i < CHORD_SIZE; ++i) chord_receive(state, notes[i], now);
    chord_receive(state, playing, now);
}

int main(void) {
    assert(CHORD_VOICES == CHORD_SIZE);
    ChordState state = {0};
    const uint8_t first[] = {60, 64, 67, 0, 0};
    const uint8_t second[] = {60, 65, 69, 0, 0};
    const uint8_t invalid[] = {60, 59, 67, 0, 0};
    const uint8_t gap[] = {60, 64, 67, 0, 75};
    frame(&state, first, 1, 100);
    assert(chord_playing(&state, 599) && !chord_playing(&state, 600));
    frame(&state, invalid, 1, 601);
    frame(&state, gap, 1, 601);
    frame(&state, first, 2, 601);
    assert(state.last_ms == 100);
    frame(&state, first, 0, 601);
    assert(!chord_playing(&state, 601));
    chord_receive(&state, 0xA7, 602);
    frame(&state, first, 1, UINT32_MAX - 10);
    assert(chord_playing(&state, 10) && !chord_playing(&state, 500));

    bool active[128] = {0};
    uint8_t next;
    bool on;
    frame(&state, first, 1, 1000);
    for(unsigned i = 0; i < 3; ++i) {
        assert(chord_next(active, &state, true, false, &next, &on) && on);
        active[next] = true;
    }
    assert(!chord_next(active, &state, true, false, &next, &on));
    frame(&state, second, 1, 1100);
    assert(chord_next(active, &state, true, false, &next, &on) && !on && next == 64);
    active[next] = false;
    assert(chord_next(active, &state, true, false, &next, &on) && !on && next == 67);
    active[next] = false;
    assert(chord_next(active, &state, true, false, &next, &on) && on && next == 65);
    active[next] = true;
    assert(chord_next(active, &state, true, true, &next, &on) && !on);
    assert(chord_next(active, &state, false, false, &next, &on) && !on);

    uint8_t triad[3];
    chord_notes(0, 0, 0, 0, 0, triad);
    assert(triad[0] == 48 && triad[1] == 52 && triad[2] == 55);
    chord_notes(2, 3, 3, 1, 0, triad);
    assert(triad[0] == 55 && triad[1] == 59 && triad[2] == 62);
    chord_notes(0, 4, 4, 1, 0, triad);
    assert(triad[0] == 50 && triad[1] == 54 && triad[2] == 57);
    chord_notes(0, 1, 0, 0, 1, triad);
    assert(triad[0] == 36 && triad[1] == 51 && triad[2] == 55);
    assert(strcmp(chord_quality(triad), "m") == 0);
    assert(pattern_lengths[3] == 2 && pattern_lengths[4] == 2 && pattern_lengths[5] == 3);

    uint8_t notes[CHORD_VOICES];
    chord_render(0, 0, 0, 0, 0, 3, 1, notes);
    const uint8_t add_bass[] = {36, 48, 52, 55, 62};
    assert(memcmp(notes, add_bass, sizeof(notes)) == 0);
    memset(active, 0, sizeof(active));
    frame(&state, add_bass, 1, 2000);
    for(unsigned i = 0; i < CHORD_SIZE; ++i) {
        assert(chord_next(active, &state, true, false, &next, &on) && on);
        active[next] = true;
    }
    chord_render(0, 0, 0, 1, 0, 3, 1, notes);
    frame(&state, notes, 1, 2100);
    while(chord_next(active, &state, true, false, &next, &on)) {
        assert(!(next == 36 && !on));
        active[next] = on;
    }
    assert(active[36]);
    chord_render(0, 0, 0, 0, 1, 1, 1, notes);
    const uint8_t sus_open[] = {36, 50, 55, 0, 0};
    assert(memcmp(notes, sus_open, sizeof(notes)) == 0);
    chord_render(0, 0, 0, 1, 0, 2, 1, notes);
    const uint8_t sus_four[] = {36, 53, 58, 60, 0};
    assert(memcmp(notes, sus_four, sizeof(notes)) == 0);
    for(unsigned k = 0; k < 12; ++k)
        for(unsigned s = 0; s < SCALE_COUNT; ++s)
            for(unsigned p = 0; p < PATTERN_COUNT; ++p)
                for(unsigned i = 0; i < pattern_lengths[p]; ++i)
                    for(unsigned v = 0; v < 2; ++v)
                        for(unsigned c = 0; c < COLOR_COUNT; ++c)
                            for(unsigned b = 0; b < 2; ++b) {
                                chord_render(k, s, p, i, v, c, b, notes);
                                ChordState decoded = {0};
                                frame(&decoded, notes, 1, 123);
                                assert(chord_playing(&decoded, 123));
                                assert(memcmp(decoded.notes, notes, sizeof(notes)) == 0);
                                if(b) assert(notes[0] == 36 + k);
                            }
}
