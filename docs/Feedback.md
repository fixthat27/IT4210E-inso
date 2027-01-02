# ESP32-S3 feedback and audio

The STM32 owns input, rendering and scoring. The S3 forwards BLE samples, plays local audio and displays the game state. You can test the LED, OLED and speaker using the touchscreen alone. Start with [board setup and UART wiring](Inso.md).

## Wiring

Disconnect power first. These pins belong to the **ESP32-S3 N16R8**. The handheld still uses GPIO16 and GPIO17 for its switches.

| Module | Connections |
|---|---|
| KY-016 common-cathode RGB | Red → GPIO4, green → GPIO5, blue → GPIO6, negative → GND. Use a separate current-limiting resistor for each color, for example 330 Ω if the module has none. |
| SSD1306 128 × 64 I²C | VCC → 3V3, GND → GND, SDA → GPIO8, SCL → GPIO9. Add pull-ups to 3.3 V if missing. |
| MAX98357A | BCLK → GPIO12, LRC/WS → GPIO13, DIN → GPIO14. Use a 5 V supply rated for the amplifier, with a shared ground. SD at 3.3 V selects the left channel. Both channels carry identical mono data. |
| Passive speaker | Connect across SPK+ and SPK−. Keep both leads isolated from GND and GPIO pins. |
| STM32F429I | PD2/RX5 → GPIO17/TX1, PC12/TX5 → GPIO18/RX1 and common GND. |

Check the [DevKitC-1 pinout](https://docs.espressif.com/projects/esp-dev-kits/en/latest/esp32s3/esp32-s3-devkitc-1/user_guide_v1.1.html) and [MAX98357A breakout](https://learn.adafruit.com/adafruit-max98357-i2s-class-d-mono-amp/pinouts) against your hardware. Keep independent 5 V supplies separate. A common-anode LED or SH1106 display requires driver changes.

## Game feedback

### Designer

[Screen3](Screen3.md) draws the HUD, pause screen and results on the LCD. The OLED has an independent S3 driver and needs no TouchGFX widgets.

### Source Code

[Bridge.ino](../S3/arduino/Bridge/Bridge.ino) and [bridge.c](../S3/idf/main/bridge.c) share [Feedback.c](../S3/arduino/Bridge/src/Feedback.c), [Audio.h](../S3/arduino/Bridge/src/Audio.h) and [Display.c](../S3/arduino/Bridge/src/Display.c). Only the bridge loop writes UART. BLE callbacks queue samples. On Arduino a separate task scans for the handheld. Playback mixes 80-sample blocks over I²S DMA and controls RGB brightness with PWM. The OLED task probes 0x3C then 0x3D, refreshes changed rows up to ten times per second and retries after two seconds if disconnected.

| Event | LED | OLED | Audio |
|---|---|---|---|
| Standby or intro | Blue | READY | Preview fades out |
| Menu or selection | Blue | PREVIEW | 20-second loop at 40% PCM gain |
| 300 | Green | PERFECT | Hit sample on combo increase |
| 100 | Yellow | GOOD 100 | Hit sample on combo increase |
| 50 | Orange | MEH 50 | Hit sample on combo increase |
| Miss | Red | MISS | No miss effect |
| Pause or results | Blue after the final flash | PAUSED or RESULT | Music stops |
| No state for 750 ms | Blue | WAIT STM32 | Playback stops |

Judgments flash for 200 ms. Between judgments, the top line reads PLAY. The other lines show points, current combo and accuracy. A combo increase triggers the local `normal-hitnormal.wav` sample from Dracula remade by Jolene. Circles, slider heads, ticks, repeats, tails and completed spinners can trigger it. Multiple increases in one status packet produce one hit. Up to four samples can overlap. Missing samples remain silent.

Double-tapping Standby starts the selected preview. The start positions come from each chart's `PreviewTime` field, 29,159 ms for Bad Apple!! and 58,962 ms for RESPAWN!!. Changing tracks fades the current selection out and the next one in over up to 300 ms each. Double-tapping a row fades the preview during the intro and starts gameplay from the beginning. Previews send no gameplay clock.

## UART and timing

The [wire format](Inso.md#packet-format) retains the 20-byte motion packet and 2-byte ACK. [InsoLink.h](../CH340/InsoLink/src/InsoLink.h) also defines these little-endian payloads.

| Direction | Bytes | Field offsets |
|---|---:|---|
| STM32 → S3 | 19 | 0 epoch u16, 2 mode u8, 3 track u8, 4 game time or preview start in ms u32, 8 score u32, 12 combo u16, 14 accuracy in hundredths of a percent u16, 16 judged object count u16, 18 history u8 |
| S3 → STM32 | 6 | 0 epoch u16, 2 estimated playback position in ms u32 |

Modes 0–4 mean Ready, Play, Pause, Result and Preview. [RhythmGame::judge()](../STM32/TouchGFX/gui/src/model/RhythmGame.cpp) shifts history left by two bits and appends 0/1/2/3 for Miss/50/100/300. [publishGame()](../STM32/TouchGFX/gui/src/common/FrontendApplication.cpp) sends changes to epoch, mode, track, combo or judgment count. Otherwise it reports every 50 ms in play and every 250 ms elsewhere, subject to GUI ticks. [UART5](../STM32/Core/Src/inso_uart.c) queues complete frames in a 256-byte FIFO. A full FIFO defers the status update to the next tick. Clock reports never refresh the handheld's 250 ms timeout.

The S3 starts at the position reported after the intro. Resume uses the paused position. Retry restarts at zero. Each start, retry and resume changes the epoch so older clock reports are ignored. During music playback the S3 reports every 25 ms, subtracting three DMA blocks (15 ms) from the written sample count. [Model::advance()](../STM32/TouchGFX/gui/src/model/Model.cpp) gradually corrects game time, ignores offsets over 200 ms and uses local timing after 150 ms without a report. Missing tracks, playback completion and I²S failures stop clock reports. Measure actual latency on the board before changing the DMA estimate.

## Prepare and flash audio

Update both the STM32 and S3 firmware for previews and hit playback. Choose either Arduino or ESP-IDF for the S3. The handheld firmware stays unchanged.

**Check the partition table first.** Both S3 builds use [partitions.csv](../S3/arduino/Bridge/partitions.csv) for 16 MB flash. For an existing IDF configuration, select the custom table `../arduino/Bridge/partitions.csv` in menuconfig. Verify that `inso_audio` starts at `0x400000` and spans `0xC00000`. Back up data before changing partitions. Flash the matching firmware and partition table first. Never use this audio offset on the handheld or a 4 MB board.

### Prepare local recordings

Recordings are excluded from Git. Use files you have permission to use, in the order of [the two charts](../STM32/TouchGFX/gui/src/model/OsuBeatmapData.cpp).

| Slot | Difficulty | Set |
|---|---|---|
| 0 | [Bad Apple!! Normal+](https://osu.ppy.sh/beatmapsets/18260#osu/65390) | 18260 |
| 1 | [RESPAWN!! Normal](https://osu.ppy.sh/beatmapsets/2651862#osu/5995447) | 2651862 |

Match each chart's `AudioFilename` and keep leading silence intact. Game time zero matches audio time zero. Do not prepend the chart's `AudioLeadIn` to the PCM.

Run [prepare_audio.py](../S3/tools/prepare_audio.py) with Python 3 and FFmpeg on PATH. Set the local hit path, then choose one of the two commands below for loose recordings or archives. Run from the repository root.

```powershell
$hit = 'F:\osu\Skins\Dracula remade by Jolene\normal-hitnormal.wav'
python -B S3/tools/prepare_audio.py "track0.mp3" "track1.ogg" --hit $hit
python -B S3/tools/prepare_audio.py "S3/build/18260.osz" "S3/build/2651862.osz" --hit $hit
```

The two archive paths are the defaults. Omit both positional arguments if the archives already have these names. Omit `--hit` for music only. A successful run prints `Ready` and writes `S3/build/inso_audio.bin` without accessing a device.

### Flash the prepared image

Close the serial monitor. Replace COM6 with the verified S3 port in an ESP-IDF PowerShell session. Confirm the flash size and partition layout before running the write command. Writing replaces the entire track list.

```powershell
python -m esptool --chip esp32s3 --port COM6 flash-id
python -m esptool --chip esp32s3 --port COM6 write-flash 0x400000 S3/build/inso_audio.bin
```

### Optional manual conversion

[pack_audio.py](../S3/tools/pack_audio.py) expects mono, signed little-endian 16-bit PCM WAV at 16 kHz. You can convert each input separately.

```powershell
ffmpeg -i source0.wav -ac 1 -ar 16000 -c:a pcm_s16le track0.wav
ffmpeg -i source1.wav -ac 1 -ar 16000 -c:a pcm_s16le track1.wav
ffmpeg -i "normal-hitnormal.wav" -ac 1 -ar 16000 -c:a pcm_s16le hit.wav
python S3/tools/pack_audio.py --track0 track0.wav --track1 track1.wav --hit hit.wav
python -m esptool --chip esp32s3 --port COM6 write-flash 0x400000 S3/build/inso_audio.bin
```

The 32-byte `INSOPCM2` header contains an eight-byte identifier followed by three pairs of unsigned 32-bit integers for the two tracks and the hit sample. Each pair stores the byte offset and sample count. Omitting the hit uses the older two-slot, 24-byte `INSOPCM1` header. Combined capacity is about 393 seconds. Avoid full-chip erasure or a padded 16 MB firmware image if you want to preserve audio.

## Verification

1. Power the S3 alone. Expect blue and WAIT STM32. Connect UART and expect READY in Standby even without the handheld.
2. With audio installed, wake the game, check PREVIEW, switch songs and start gameplay. Compare hits, misses, LED colors and OLED values with the LCD. Check both handheld buttons and the ACK log.
3. Pause, resume, retry and quit. Disconnect the status wire to verify timeout, then reconnect and check playback alignment.
4. If you hear only hits, check track order, WAV format, partition layout and logged sample counts. For a blank display, check the controller and I²C address.

Run these host tests from the repository root.

```powershell
gcc -std=c11 -Wall -Wextra -Werror -O2 -ICH340/InsoLink/src -IS3/arduino/Bridge/src S3/tests/feedback.c -o "$env:TEMP/inso-feedback.exe"
& "$env:TEMP/inso-feedback.exe"
python -B S3/tests/test_pack_audio.py
```
