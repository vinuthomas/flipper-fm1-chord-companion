// SPDX-License-Identifier: GPL-3.0-only
#include <stdbool.h>
#include <stdint.h>

#include "driver/uart.h"
#include "esp_err.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "tusb.h"
#include "tinyusb.h"
#include "tinyusb_default_config.h"
#include "protocol.h"

#define MIDI_VELOCITY 70
#define UART_RX_PIN 44
#define UART_TX_PIN 43

static const char* strings[] = {
    (const char[]){0x09, 0x04},
    "Shrub Companion Prototype",
    "Shrub MIDI POC",
    "POC-001",
    "MIDI",
};

enum { ITF_MIDI = 0, ITF_MIDI_STREAMING, ITF_COUNT };
#define MIDI_CONFIG_LENGTH (TUD_CONFIG_DESC_LEN + TUD_MIDI_DESC_LEN)
static const uint8_t config_descriptor[] = {
    TUD_CONFIG_DESCRIPTOR(1, ITF_COUNT, 0, MIDI_CONFIG_LENGTH, 0, 100),
    TUD_MIDI_DESCRIPTOR(ITF_MIDI, 4, 0x01, 0x81, 64),
};

void app_main(void) {
    const uart_config_t uart = {
        .baud_rate = 115200,
        .data_bits = UART_DATA_8_BITS,
        .parity = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_DEFAULT,
    };
    ESP_ERROR_CHECK(uart_driver_install(UART_NUM_0, 1024, 0, 0, NULL, 0));
    ESP_ERROR_CHECK(uart_param_config(UART_NUM_0, &uart));
    ESP_ERROR_CHECK(uart_set_pin(UART_NUM_0, UART_TX_PIN, UART_RX_PIN,
                                 UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE));

    tinyusb_config_t usb = TINYUSB_DEFAULT_CONFIG();
    usb.descriptor.string = strings;
    usb.descriptor.string_count = sizeof(strings) / sizeof(strings[0]);
    usb.descriptor.full_speed_config = config_descriptor;
    ESP_ERROR_CHECK(tinyusb_driver_install(&usb));

    ChordState state = {0};
    bool mounted = false;
    bool clear_notes = false;
    bool active[128] = {0};
    for(;;) {
        uint8_t bytes[64];
        int length = uart_read_bytes(UART_NUM_0, bytes, sizeof(bytes), pdMS_TO_TICKS(10));
        uint32_t now = (uint32_t)(esp_timer_get_time() / 1000);
        for(int i = 0; i < length; i++) chord_receive(&state, bytes[i], now);

        bool connected = tud_midi_mounted();
        if(connected && !mounted) clear_notes = true;
        mounted = connected;
        if(!connected) continue;

        uint8_t incoming[4];
        while(tud_midi_available() && tud_midi_packet_read(incoming)) {
            if((incoming[0] & 0x0F) == 0x0F && incoming[1] == 0xF8) {
                uart_write_bytes(UART_NUM_0, (const char*)&incoming[1], 1);
            }
        }
        uint8_t note;
        bool on;
        bool playing = chord_playing(&state, now);
        if(clear_notes && !chord_next(active, &state, playing, true, &note, &on)) {
            clear_notes = false;
        }
        if(chord_next(active, &state, playing, clear_notes, &note, &on)) {
            const uint8_t packet[] = {on ? 0x09 : 0x08, on ? 0x90 : 0x80,
                                      note, on ? MIDI_VELOCITY : 0};
            if(tud_midi_packet_write(packet)) active[note] = on;
        }
    }
}
