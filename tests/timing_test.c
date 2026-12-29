// SPDX-License-Identifier: GPL-3.0-only
#include <assert.h>
#include "timing.h"

int main(void) {
    ClickState click = {0};
    assert(click_update(&click, 100, true) == ClickNone);
    assert(click_update(&click, 450, false) == ClickNone);
    assert(click_update(&click, 451, false) == ClickSingle);
    assert(click_update(&click, 500, true) == ClickNone);
    assert(click_update(&click, 700, true) == ClickDouble);
    assert(click_update(&click, UINT32_MAX - 100, true) == ClickNone);
    assert(click_update(&click, 50, true) == ClickDouble);
    assert(click_update(&click, 1000, true) == ClickNone);
    assert(click_update(&click, 1400, true) == ClickSingle);
    assert(click.pending);
    assert(click_update(&click, 1751, false) == ClickSingle);
    MidiClock clock = {0};
    for(unsigned i = 0; i < 24; ++i)
        assert(!midi_clock_pulse(&clock, i * 20, false, 1));
    assert(!midi_clock_pulse(&clock, 480, false, 1));
    assert(clock.bpm == 125);
    clock.pulses = 0;
    for(unsigned i = 0; i < 95; ++i)
        assert(!midi_clock_pulse(&clock, 500 + i * 20, true, 1));
    assert(midi_clock_pulse(&clock, 2400, true, 1));
    for(unsigned i = 0; i < 191; ++i)
        assert(!midi_clock_pulse(&clock, 2420 + i * 20, true, 2));
    assert(midi_clock_pulse(&clock, 6240, true, 2));
    midi_clock_expire(&clock, 7741);
    assert(!clock.seen && clock.bpm == 0 && clock.pulses == 0);
    assert(!midi_clock_pulse(&clock, UINT32_MAX - 10, true, 1));
    assert(!midi_clock_pulse(&clock, 10, true, 1));
    assert(clock.seen && clock.pulses == 2);
    clock = (MidiClock){0};
    for(unsigned i = 0; i < 25; ++i) midi_clock_pulse(&clock, (i * 500) / 24, false, 1);
    assert(clock.bpm == 120);
    clock = (MidiClock){0};
    for(unsigned i = 0; i < 25; ++i) midi_clock_pulse(&clock, i, false, 1);
    assert(clock.bpm == 0);
    assert(chord_duration_ms(120, 1) == 2000);
    assert(chord_duration_ms(120, 4) == 8000);
    assert(!deadline_reached(UINT32_MAX - 10, 20));
    assert(deadline_reached(20, 20));
    assert(deadline_reached(21, 20));
}
