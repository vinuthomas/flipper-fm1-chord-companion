// SPDX-License-Identifier: GPL-3.0-only
#include <furi.h>
#include <furi_hal.h>
#include <gui/gui.h>
#include <gui/view_port.h>
#include <stdatomic.h>
#include <stdio.h>
#include "chords.h"
#include "timing.h"

typedef struct {
    FuriMessageQueue* input;
    FuriStreamBuffer* midi_clock;
    atomic_bool clock_lost;
    atomic_uint timing;
    atomic_uint display;
    atomic_bool exit;
    bool serial_ready;
} App;

static void draw(Canvas* canvas, void* context) {
    App* app = context;
    unsigned value = atomic_load(&app->display);
    unsigned timing = atomic_load(&app->timing);
    unsigned key = value & 15;
    unsigned scale = (value >> 4) & 7;
    unsigned pattern = (value >> 7) & 7;
    unsigned position = (value >> 10) & 3;
    unsigned field = (value >> 12) & 15;
    bool playing = (value >> 16) & 1;
    unsigned open = (value >> 17) & 1;
    unsigned color = (value >> 18) & 3;
    unsigned bass = (value >> 20) & 1;
    bool automatic = (value >> 21) & 1;
    unsigned bpm = timing & 511;
    bool external = (timing >> 9) & 1;
    bool clock_seen = (timing >> 10) & 1;
    unsigned bars = (timing >> 11) & 31;
    char line[48];
    uint8_t notes[3];
    chord_notes(key, scale, pattern, position, open, notes);
    canvas_clear(canvas);
    canvas_set_font(canvas, FontPrimary);
    canvas_draw_str(canvas, 1, 9, "FM-1 Chords");
    canvas_set_font(canvas, FontSecondary);
    if(!app->serial_ready) {
        canvas_draw_str(canvas, 1, 31, "UART busy - close UART apps");
        canvas_draw_str(canvas, 1, 62, "Back: exit");
        return;
    }
    if(field >= 6) {
        snprintf(line, sizeof(line), "%cClock: %s", field == 6 && !playing ? '>' : ' ', external ? "MIDI" : "Internal");
        canvas_draw_str(canvas, 1, 20, line);
        if(external && !clock_seen) snprintf(line, sizeof(line), "%cBPM: -- (no clock)", field == 7 && !playing ? '>' : ' ');
        else if(external && bpm == 0) snprintf(line, sizeof(line), "%cBPM: measuring", field == 7 && !playing ? '>' : ' ');
        else snprintf(line, sizeof(line), "%cBPM: %u%s", field == 7 && !playing ? '>' : ' ', bpm, external ? " MIDI" : "");
        canvas_draw_str(canvas, 1, 31, line);
        snprintf(line, sizeof(line), "%cBars per chord: %u", field == 8 && !playing ? '>' : ' ', bars);
        canvas_draw_str(canvas, 1, 42, line);
    } else {
        snprintf(line, sizeof(line), "%cKey %s  %cScale %s", field == 0 && !playing ? '>' : ' ',
                 pitch_names[key], field == 1 && !playing ? '>' : ' ', scale_names[scale]);
        canvas_draw_str(canvas, 1, 20, line);
        snprintf(line, sizeof(line), "%c%s", field == 2 && !playing ? '>' : ' ', pattern_names[pattern]);
        canvas_draw_str(canvas, 1, 31, line);
        snprintf(line, sizeof(line), "%c%s", field == 3 && !playing ? '>' : ' ', open ? "Open" : "Close");
        canvas_draw_str(canvas, 73, 31, line);
        snprintf(line, sizeof(line), "%c%s", field == 4 && !playing ? '>' : ' ', color_names[color]);
        canvas_draw_str(canvas, 1, 42, line);
        snprintf(line, sizeof(line), "%cBass %s", field == 5 && !playing ? '>' : ' ', bass ? "On" : "Off");
        canvas_draw_str(canvas, 73, 42, line);
    }
    const char* quality = color == 1 ? "sus2" : color == 2 ? "sus4" : chord_quality(notes);
    snprintf(line, sizeof(line), "%s %u/%u %s%s%s", !playing ? "Stop" : automatic ? "Auto" : "Hold", position + 1,
             pattern_lengths[pattern], pitch_names[notes[0] % 12], quality, color == 3 ? "add9" : "");
    canvas_draw_str(canvas, 1, 53, line);
    canvas_draw_str(canvas, 1, 63,
                    playing && automatic && external && !clock_seen ? "NO MIDI CLOCK" :
                    playing ? "L/R chord  OK stop" : "U/D select L/R set OK go");
}

static void input(InputEvent* event, void* context) {
    App* app = context;
    if(event->type != InputTypePress && event->type != InputTypeRepeat) return;
    if(event->key == InputKeyBack && event->type == InputTypePress) atomic_store(&app->exit, true);
    else if(event->key != InputKeyBack && (event->key != InputKeyOk || event->type == InputTypePress))
        furi_message_queue_put(app->input, &event->key, 0);
}

static void uart_rx(FuriHalSerialHandle* serial, FuriHalSerialRxEvent event, void* context) {
    App* app = context;
    if(event & FuriHalSerialRxEventData) {
        while(furi_hal_serial_async_rx_available(serial)) {
            uint8_t byte = furi_hal_serial_async_rx(serial);
            if(byte == 0xF8 && furi_stream_buffer_send(app->midi_clock, &byte, 1, 0) != 1)
                atomic_store(&app->clock_lost, true);
        }
    }
    if(event & (FuriHalSerialRxEventFrameError | FuriHalSerialRxEventNoiseError |
                FuriHalSerialRxEventOverrunError | FuriHalSerialRxEventParityError))
        atomic_store(&app->clock_lost, true);
}

int32_t shrub_companion_app(void* context) {
    UNUSED(context);
    App app = {.input = furi_message_queue_alloc(8, sizeof(InputKey)),
               .midi_clock = furi_stream_buffer_alloc(256, 1)};
    atomic_init(&app.display, 0);
    atomic_init(&app.timing, 0);
    atomic_init(&app.clock_lost, false);
    atomic_init(&app.exit, false);
    FuriHalSerialHandle* serial = furi_hal_serial_control_acquire(FuriHalSerialIdUsart);
    app.serial_ready = serial != NULL;
    if(serial) {
        furi_hal_serial_init(serial, 115200);
        furi_hal_serial_async_rx_start(serial, uart_rx, &app, true);
    }
    Gui* gui = furi_record_open(RECORD_GUI);
    ViewPort* view = view_port_alloc();
    view_port_draw_callback_set(view, draw, &app);
    view_port_input_callback_set(view, input, &app);
    gui_add_view_port(gui, view, GuiLayerFullscreen);

    unsigned key = 0, scale = 0, pattern = 0, position = 0, field = 0, open = 0, color = 0, bass = 0;
    unsigned bpm = 120, bars = 4;
    bool playing = false, automatic = false, external = false;
    uint32_t next_chord = 0, last_frame = 0, last_draw = 0;
    MidiClock clock = {0};
    ClickState click = {0};
    while(!atomic_load(&app.exit)) {
        bool dirty = false;
        InputKey pressed;
        bool got_input = furi_message_queue_get(app.input, &pressed, 10) == FuriStatusOk;
        uint32_t now = furi_get_tick();
        ClickResult result = click_update(&click, now, got_input && pressed == InputKeyOk && serial);
        if(result == ClickSingle) {
            playing = !playing;
            automatic = false;
            dirty = true;
        } else if(result == ClickDouble) {
            playing = true;
            automatic = true;
            clock.pulses = 0;
            next_chord = now + chord_duration_ms(bpm, bars);
            dirty = true;
        }
        if(got_input && pressed != InputKeyOk) {
            if(playing && (pressed == InputKeyLeft || pressed == InputKeyRight)) {
                if(pressed == InputKeyLeft) position = (position + pattern_lengths[pattern] - 1) % pattern_lengths[pattern];
                else position = (position + 1) % pattern_lengths[pattern];
                clock.pulses = 0;
                next_chord = now + chord_duration_ms(bpm, bars);
                dirty = true;
            } else if(playing && (pressed == InputKeyUp || pressed == InputKeyDown)) {
                field = field >= 6 ? 0 : 6;
            } else if(!playing && pressed == InputKeyUp) field = (field + 8) % 9;
            else if(!playing && pressed == InputKeyDown) field = (field + 1) % 9;
            else if(!playing && (pressed == InputKeyLeft || pressed == InputKeyRight)) {
                int delta = pressed == InputKeyRight ? 1 : -1;
                if(field == 0) key = (key + 12 + delta) % 12;
                else if(field == 1) scale = (scale + SCALE_COUNT + delta) % SCALE_COUNT;
                else if(field == 2) pattern = (pattern + PATTERN_COUNT + delta) % PATTERN_COUNT;
                else if(field == 3) open = !open;
                else if(field == 4) color = (color + COLOR_COUNT + delta) % COLOR_COUNT;
                else if(field == 5) bass = !bass;
                else if(field == 6) external = !external;
                else if(field == 7 && !external) {
                    if(delta > 0 && bpm < 240) ++bpm;
                    if(delta < 0 && bpm > 40) --bpm;
                } else if(field == 8) {
                    if(delta > 0 && bars < 16) ++bars;
                    if(delta < 0 && bars > 1) --bars;
                }
                position = 0;
                dirty = true;
            }
        }
        if(atomic_exchange(&app.clock_lost, false)) {
            clock = (MidiClock){0};
            furi_stream_buffer_reset(app.midi_clock);
        }
        uint8_t pulses[64];
        size_t count;
        while((count = furi_stream_buffer_receive(app.midi_clock, pulses, sizeof(pulses), 0)) > 0) {
            for(size_t i = 0; i < count; ++i) {
                if(midi_clock_pulse(&clock, now, playing && automatic && external, bars)) {
                    position = (position + 1) % pattern_lengths[pattern];
                    dirty = true;
                }
            }
        }
        midi_clock_expire(&clock, now);
        if(playing && automatic && !external && deadline_reached(now, next_chord)) {
            do {
                position = (position + 1) % pattern_lengths[pattern];
                next_chord += chord_duration_ms(bpm, bars);
            } while(deadline_reached(now, next_chord));
            dirty = true;
        }
        if(atomic_load(&app.exit)) playing = false;
        uint8_t notes[CHORD_VOICES];
        chord_render(key, scale, pattern, position, open, color, bass, notes);
        if(serial && (dirty || (uint32_t)(now - last_frame) >= 50)) {
            const uint8_t frame[] = {0xA7, notes[0], notes[1], notes[2], notes[3], notes[4], playing ? 1 : 0};
            furi_hal_serial_tx(serial, frame, sizeof(frame));
            last_frame = now;
        }
        atomic_store(&app.display, key | (scale << 4) | (pattern << 7) |
                     (position << 10) | (field << 12) | ((unsigned)playing << 16) |
                     (open << 17) | (color << 18) | (bass << 20) | ((unsigned)automatic << 21));
        atomic_store(&app.timing, (external ? clock.bpm : bpm) | ((unsigned)external << 9) |
                     ((unsigned)clock.seen << 10) | (bars << 11));
        if(dirty || got_input || (uint32_t)(now - last_draw) >= 100) {
            view_port_update(view);
            last_draw = now;
        }
    }
    if(serial) {
        uint8_t notes[CHORD_VOICES];
        chord_render(key, scale, pattern, position, open, color, bass, notes);
        const uint8_t off[] = {0xA7, notes[0], notes[1], notes[2], notes[3], notes[4], 0};
        furi_hal_serial_tx(serial, off, sizeof(off));
        furi_hal_serial_tx_wait_complete(serial);
        furi_hal_serial_async_rx_stop(serial);
    }
    view_port_enabled_set(view, false);
    gui_remove_view_port(gui, view);
    view_port_free(view);
    furi_record_close(RECORD_GUI);
    if(serial) {
        furi_hal_serial_deinit(serial);
        furi_hal_serial_control_release(serial);
    }
    furi_stream_buffer_free(app.midi_clock);
    furi_message_queue_free(app.input);
    return 0;
}
