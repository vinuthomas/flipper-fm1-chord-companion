# Flipper FM-1 Chord Companion

A Flipper Zero chord player for the M-VAVE FM-1. The app sends chord notes
through the official Flipper Wi-Fi Developer Board over USB MIDI. It works with
FM-1 firmware that supports USB MIDI host mode, including Shrub and InfeKt-FM1.
This is an independent project and is not affiliated with Flipper Devices,
M-VAVE, Shrub or InfeKt-FM1.

*Illustrative mock-up of the app screen, not a device screenshot.*
![Illustration of a Flipper Zero displaying the FM-1 Chords app and its controls](docs/images/flipper-chord-companion-illustration.png)


*The actual chord player running with an FM-1 and the Wi-Fi Developer Board.*
![FM-1 connected to a Flipper Zero running FM-1 Chords through the Wi-Fi Developer Board](docs/images/fm1-flipper-setup.jpg)



## Status

The single-note prototype was tested with Logic Pro and with the FM-1 in Shrub
USB host mode while the Flipper powered the Wi-Fi board. The current source
adds a manually controlled chord player. The user confirmed it works with the
Flipper, Wi-Fi board and FM-1 running both Shrub and InfeKt-FM1. Dorian,
Lydian, shorter patterns, open voicing, chord colours, the bass pedal and
automatic timing are built. The user confirmed incoming MIDI clock works with
InfeKt-FM1. MIDI clock with Shrub and automatic timing accuracy still need
hardware testing. This version requires the matching board firmware and app.

Choose any key, a major, natural minor, harmonic minor, Dorian or Lydian scale
and a pattern. The patterns have two to four diatonic triads, built by stacking
alternate scale notes:

| Pattern | Degrees | Example in C major |
| --- | --- | --- |
| Classic | 1 - 4 - 5 - 1 | C - F - G - C |
| Flow | 1 - 5 - 6 - 4 | C - G - Am - F |
| Lift | 6 - 4 - 1 - 5 | Am - F - C - G |
| Drift | 1 - 4 | C - F |
| Horizon | 1 - 2 | C - Dm |
| Descent | 1 - 7 - 6 | C - Bdim - Am |

The same scale degrees use the chosen scale's chord qualities: in C natural
minor Classic is Cm - Fm - Gm - Cm, while harmonic minor uses G major for its
fifth chord. See [diatonic major and minor triads](https://www.hoffmanacademy.com/blog/diatonic-chords-in-major-and-minor-keys)
and [minor scale chord qualities](https://www.jroc.us/courses/lesson/chord-progressions/triads-in-minor-key-1).
Dorian Drift in D gives Dm - G; Lydian Horizon in C gives C - D. The shorter
patterns can be used with any available scale, so their chord qualities vary.
Choose Close to play the three notes together or Open to lower the root by one
octave. The chord labels show the same harmony in either voicing. The pattern
names suggest options to try, not guaranteed moods.

Choose Triad, Sus2, Sus4 or Add9. Sus2 and Sus4 replace the third and use a
perfect fifth. Add9 keeps the triad and adds a ninth. Colour notes can fall
outside the selected scale. Bass On holds the selected key's root below the
chords. Add9 with bass can use five simultaneous notes, so a patch with limited
polyphony or heavy unison may drop notes.

The Flipper sends a seven-byte chord state every 50 ms over its main UART
(115200 baud, 8N1). The ESP32-S2 receives it on UART0 RX GPIO44 and sends USB
MIDI channel 1. If updates stop for 500 ms it releases the notes it has sent.
It releases obsolete notes before playing new ones and clears its tracked notes
on USB reconnect. Incoming USB MIDI clock pulses travel back to the Flipper over
UART. It does not send SysEx or edit presets.

## Prerequisites

- Flipper Zero with an SD card and the official Wi-Fi Developer Board
  (ESP32-S2-WROVER, USB-C).
- FM-1 running a version of Shrub or InfeKt-FM1 with USB MIDI host support.
- USB-C data cable to connect the board to the FM-1.
- A computer with ESP-IDF 5.4 or 5.5 and uFBT to build the two components.
  The commands below have been tested on macOS.

Use Espressif's official [ESP-IDF setup instructions](https://docs.espressif.com/projects/esp-idf/en/v5.4.2/esp32s2/get-started/index.html).

## Build, back up, and flash

From the repository root, in an activated ESP-IDF shell:

```sh
cd firmware/usb-midi-poc
idf.py set-target esp32s2
idf.py build
```

Build before touching the board's flash. The first build downloads the pinned
Espressif TinyUSB component and dependencies and creates a dependency lockfile.

**Flashing replaces the developer board's current firmware, not the Flipper's
or FM-1's firmware.** Before flashing, save the full board flash to a private
backup (do not commit the backup; it may contain Wi-Fi credentials).

1. Disconnect the board from the Flipper.
2. Connect the board to the Mac via USB-C. Hold BOOT, press/release RESET, then
   release BOOT to enter the ESP32-S2 ROM download mode.
3. Run `ls /dev/cu.*` and identify the newly appeared USB serial port. Set PORT
   to the actual path; do not guess.

```sh
PORT=/dev/cu.usbmodemREPLACE_ME
python -m esptool --chip esp32s2 --port "$PORT" flash_id
```

If the reported capacity is 4 MB, read the entire flash into a **new** private
file. The timestamp keeps later backups separate from the original firmware:

```sh
mkdir -p ../../backups
chmod 700 ../../backups
BACKUP="../../backups/board-$(date +%Y%m%d-%H%M%S).bin"
if [ -e "$BACKUP" ]; then
  printf 'Backup already exists: %s\n' "$BACKUP" >&2
else
  (umask 077; python -m esptool --chip esp32s2 --port "$PORT" \
    read_flash 0x0 0x400000 "$BACKUP") &&
    wc -c "$BACKUP" && shasum -a 256 "$BACKUP"
fi
```

Verify the backup is exactly 4194304 bytes and keep it somewhere safe. It may
contain credentials. If the capacity differs, use its actual size instead.
These commands use the v4 CLI bundled with ESP-IDF 5.4; v5 uses hyphenated
command names such as `read-flash`.

Only when ready to replace the developer board firmware:

```sh
idf.py -p "$PORT" flash
```

Then release BOOT if held and press/release RESET. The device should switch
from ROM serial to MIDI, identifying itself as **Shrub MIDI POC**. It does not
implement a USB serial console. To flash again, repeat the BOOT/RESET procedure.

## Build and test the Flipper app

```sh
cd app/shrub_companion
ufbt
```

Install `dist/shrub_companion.fap` to the Flipper's SD card under
`apps/GPIO/` using qFlipper or another supported file transfer method. Flash
and test the ESP32 firmware separately before connecting the board to the
Flipper. The app and board firmware must be updated together; older versions do not
understand the current five-note chord protocol.

## Connect to the FM-1

The direct setup was tested with both Shrub and InfeKt-FM1. The Flipper powers
the Wi-Fi board; its USB-C port carries MIDI to the FM-1.

1. Disconnect the Flipper from the Mac, turn it off and attach the Wi-Fi board
   in its normal orientation. Turn the Flipper on.
2. Connect the Wi-Fi board's USB-C port to the FM-1 with a USB data cable.
3. Follow the setup for the firmware running on the FM-1 below. Select a
   polyphonic patch and start with a low volume.

### Shrub

1. Set **USB MODE** to **HOST**. Menu names can vary by Shrub version.
2. Set the MIDI input channel to **1** or **Omni**. The chord player sends on
   channel 1.
3. After playing, restore **DEVICE** mode if you need the USB editor or USB audio.

### InfeKt-FM1

These menu names follow the [InfeKt-FM1 guide](https://j0kerpack.github.io/InfeKt-FM1/guide.html)
and may change in other versions.

1. Turn Bluetooth off under **GLO > BLUETOOTH**.
2. Open **GLO > USB HOST** and turn **K4 right** to enable host mode.
3. Under **GLO > MIDI > CHANNELS**, set the desired part's **IN** to **1** or
   **Omni**. The chord player sends on channel 1.
4. USB audio and the web installer are unavailable while the FM-1 is in host
   mode. To switch host mode off, turn K4 left on **GLO > USB HOST**. The guide
   also says a computer connected at power-on keeps the FM-1 in device mode.

### Play chords

On the Flipper, open **Apps > GPIO > Flipper FM-1 Chord Companion**. The
previously installed version may still appear as **Shrub Companion** until the
app is updated:

1. While stopped, use Up and Down to select Key, Scale, Pattern, voicing,
   colour, Bass, Clock, BPM or Bars. Use Left and Right to change the selection.
   The timing settings appear on a separate screen when selected.
2. Single-press OK to hold the displayed chord. Double-press OK to start
   automatic progression. A single press of OK stops either mode. Single presses
   take about 350 ms to respond so the app can detect a double press.
3. During playback, Left and Right move to the previous or next chord and restart
   the chord interval. Up or Down switches between chord and timing screens.
   Back exits. Settings can be changed while stopped.

Clock can be **Internal** or **MIDI**. Internal uses the app's BPM setting
(40–240); it does not set the FM-1's tempo or send MIDI clock. MIDI listens for
24 MIDI clock pulses per beat, estimates the incoming BPM and follows that
clock's tempo. Set Bars to 1–16 bars per chord; a bar is four quarter-note
beats. The count starts when automatic playback is started or manually stepped,
so it does not automatically align to the source's bar boundaries. MIDI Start,
Stop and song position are not followed.

### MIDI clock from InfeKt-FM1

The user confirmed the clock return path works with InfeKt-FM1. Menu names can
vary by version; see the [InfeKt-FM1 guide](https://j0kerpack.github.io/InfeKt-FM1/guide.html).

1. Set up USB HOST and MIDI input as described above, with Bluetooth off.
2. Under **GLO > MIDI > CLOCK**, choose **MASTER**.
3. Under **GLO > MIDI > OUT**, set **PORTS** to **USB** or **USB+BT** if offered.
4. Set the FM-1 tempo with **ALGO**. On the Flipper, select **Clock: MIDI**.
   The timing screen should show the measured BPM after about a beat of clock.
5. Set **Bars per chord**, then double-press OK to start auto progression.

### MIDI clock from Shrub

Shrub USB host versions can send MIDI clock back over USB. This specific clock
setup has not yet been tested with this project. USB host and MIDI output
settings vary between Shrub versions; [this Shrub 1.50 overview](https://www.noiseharmony.com/post/xfer-shrub-v150-16-voices)
describes the host connection and MIDI output.

1. Set **USB MODE** to **HOST** and the MIDI input channel to **1** or **Omni**
   as described above. Confirm the version supports USB host MIDI output.
2. Set Shrub's tempo and ensure its MIDI clock is sent over USB. Check the
   version's global MIDI output or clock settings if needed; the exact clock
   output control has not been verified here.
3. On the Flipper, select **Clock: MIDI** and check for a measured BPM. Set
   **Bars per chord**, then double-press OK to start auto progression.

If the app says **NO MIDI CLOCK**, check USB host mode and the source's clock
output settings. The current chord is held while clock is absent; the count
restarts when clock resumes. Automatic changes follow the pulse count from when
you start or manually step; MIDI Start, Stop and song position are not followed.

If there is no sound, check that the FM-1 is in host mode, the chosen part
listens on channel 1 or Omni and the patch is polyphonic. If notes drop out,
try a simpler patch or reduce unison. Check the cable carries data and the
Flipper is on. For InfeKt-FM1, also check Bluetooth is off.

If a note hangs, disconnect the board's USB cable or use the FM-1's MIDI panic.
In InfeKt-FM1, briefly hold **OCT- and OCT+** together for panic. UART timeout
and USB reconnection still need hardware testing. This prototype reports itself
as bus-powered and does not monitor VBUS; its self-powered USB behavior needs
further testing.

## Recovery

Disconnect the board from the Flipper and re-enter ROM download mode via
BOOT/RESET. Identify its serial `PORT` again. Select the verified backup for
this exact board and flash size, check the path and checksum, then restore it:

```sh
BACKUP=../../backups/REPLACE_WITH_YOUR_VERIFIED_BACKUP.bin
python -m esptool --chip esp32s2 --port "$PORT" write_flash 0x0 "$BACKUP"
```

Reset the board. The official firmware recovery instructions are also available
in [Flipper developer documentation](https://developer.flipper.net/flipperzero/doxygen/dev_board.html).

## Run the host tests

From the repository root, using a C compiler such as `cc`:

```sh
cc -std=c11 -Wall -Wextra -Werror -Ifirmware/usb-midi-poc/main \
  -Iapp/shrub_companion tests/protocol_test.c -o /tmp/fm1-protocol-test
/tmp/fm1-protocol-test
cc -std=c11 -Wall -Wextra -Werror -Iapp/shrub_companion \
  tests/timing_test.c -o /tmp/fm1-timing-test
/tmp/fm1-timing-test
```

These tests cover chord construction, note transitions and timing logic. They
do not replace USB MIDI or hardware testing.

## License

[GNU General Public License v3.0 only](LICENSE). ESP-IDF, TinyUSB and the
Flipper SDK are separate dependencies with their own licenses.

## Future work

Consider parameters, transport and bar alignment, sequencing and ambient modulation.
The S2 board has Wi-Fi but no native Bluetooth.

## Hardware and SDK references

- [Flipper Wi-Fi Developer Board](https://developer.flipper.net/flipperzero/doxygen/dev_board.html)
- [Official board schematic](https://cdn.flipperzero.one/Flipper_Zero_WI-FI_Module_V1_Schematic.PDF)
- [Espressif TinyUSB MIDI example](https://github.com/espressif/esp-idf/tree/master/examples/peripherals/usb/device/tusb_midi)
- [TinyUSB component v2.0.1~1](https://components.espressif.com/components/espressif/esp_tinyusb/versions/2.0.1~1)
