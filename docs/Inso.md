# Inso setup and testing

The ESP32 handheld reads a motion sensor and two switches. The ESP32-S3 forwards their readings to the STM32F429I Discovery, which draws the game, moves the cursor and scores hits. The touchscreen works on its own. The S3 also drives [the RGB LED, OLED and audio amplifier](Feedback.md).

```text
MPU-6500 + switches → ESP32 → BLE notifications → ESP32-S3
                                                   │ UART1 TX17 → UART5 RX PD2   motion and audio time
                                                   └ UART1 RX18 ← UART5 TX PC12  acknowledgements and score
```

See the [project workflow and task list](https://docs.google.com/document/d/17E54nCM5CNXOUAflhUuOUaGvmvgTVZlDRCqjeXNVtRE/edit?tab=t.jye9dsebiiqn) and [game documentation](README.md).

## 1. Wiring

Disconnect power before wiring. Check the GPIO labels on the actual boards. CH340 identifies the handheld's USB-to-serial adapter. Select ESP32 as the target for that board.

### Handheld

| ESP32 | MPU-6500 or switch | Notes |
|---|---|---|
| GPIO21 / GPIO22 | SDA / SCL | 100 kHz I²C. If needed, add a 4.7 kΩ pull-up on each line to 3.3 V after checking VDDIO compatibility. |
| 3V3 / GND | VCC / GND | Confirm the breakout supports 3.3 V power and logic. |
| GND | AD0 and FSYNC | AD0 low selects 0x68. Both builds also probe 0x69. |
| IMU VDDIO | nCS | Keep high for I²C. Use a 10 kΩ pull-up if needed. Leave INT, EDA and ECL open. |
| GPIO16 (RX2) | SW1, click | Connect a normally open switch between GPIO16 and GND. |
| GPIO17 (TX2) | SW2, recenter | Connect a second normally open switch between GPIO17 and GND. |

Both inputs use internal pull-ups and read LOW when pressed. Leave UART2 disabled. GPIO16 and GPIO17 share a header with the I²C pins on the [DevKitC V4](https://docs.espressif.com/projects/esp-dev-kits/en/latest/esp32/esp32-devkitc/user_guide.html). Verify the pinout on 30-pin boards. ESP32-WROVER reserves both pins for memory, and [some WROOM-32E variants](https://documentation.espressif.com/esp32-wroom-32e_esp32-wroom-32ue_datasheet_en.pdf#page=12) use GPIO16 for PSRAM. If unavailable, use spare GPIOs such as 25 and 26 and update [InsoMotion.h](../CH340/InsoLink/src/InsoMotion.h) before building.

### Bridge and Discovery

Power each kit over its own USB cable. Connect the three lines below using 3.3 V logic. Keep the two kits' 5 V and 3V3 supplies separate. Check the [S3 DevKitC-1 headers](https://docs.espressif.com/projects/esp-dev-kits/en/latest/esp32s3/esp32-s3-devkitc-1/user_guide_v1.1.html) and [Discovery MB1075 manual](https://www.st.com/resource/en/user_manual/um1670-.pdf).

| ESP32-S3 | STM32F429I | Direction |
|---|---|---|
| GPIO17 TX1, J1-10 | PD2 RX5, P1-40 | Motion, buttons and playback time to the game |
| GPIO18 RX1, J1-11 | PC12 TX5, P1-43 | ACKs and game state to the S3 |
| GND | GND | Shared reference |

Testing without PC12 leaves `ack=0` and disables playback commands and score feedback. GPIO17 on the handheld is independent of GPIO17 on the S3.

## 2. Build and flash

Run PowerShell commands from the repository root. Pick one framework per ESP. Both combinations use the same BLE and UART formats. Replace the example ports after identifying each device. Close serial monitors before writing flash.

### Arduino

Use Arduino-ESP32 3.3.12 with its bundled BLE and Wire libraries. For Arduino IDE, copy [InsoLink](../CH340/InsoLink/) into the sketchbook's `libraries` directory and restart the IDE. Open [Controller.ino](../CH340/arduino/Controller/Controller.ino) as ESP32 Dev Module or [Bridge.ino](../S3/arduino/Bridge/Bridge.ino) as ESP32S3 Dev Module. Select 16 MB flash and OPI PSRAM for the N16R8.

```powershell
arduino-cli compile --fqbn esp32:esp32:esp32 --library CH340/InsoLink CH340/arduino/Controller
arduino-cli compile --fqbn esp32:esp32:esp32s3:FlashSize=16M,PSRAM=opi --library CH340/InsoLink S3/arduino/Bridge
```

For CLI upload, add `--upload --port COM5` for the handheld or `--upload --port COM6` for the S3 to the corresponding compile command.

### ESP-IDF

Use ESP-IDF 6.1 PowerShell. The projects select their own targets. The defaults use NimBLE and a 1 kHz FreeRTOS tick. Check that the handheld has 4 MB of flash and the S3 has 16 MB.

```powershell
idf.py -C CH340/idf build
idf.py -C S3/idf build
```

If the toolchain rejects spaces in paths, build in a temporary directory. Keep the shared headers, S3 drivers and partition table together.

```powershell
$work = Join-Path $env:TEMP ("inso-" + [guid]::NewGuid().ToString("N"))
New-Item -ItemType Directory -Path "$work/CH340","$work/S3" | Out-Null
Copy-Item -LiteralPath CH340/InsoLink -Destination "$work/CH340" -Recurse
Copy-Item -LiteralPath S3/arduino -Destination "$work/S3" -Recurse
foreach ($board in "CH340","S3") {
    New-Item -ItemType Directory -Path "$work/$board/idf" | Out-Null
    Copy-Item -LiteralPath "$board/idf/main","$board/idf/CMakeLists.txt","$board/idf/sdkconfig.defaults" -Destination "$work/$board/idf" -Recurse
    idf.py -C "$work/$board/idf" build
}
```

From the corresponding IDF project directory, run `idf.py -p COM5 flash monitor` for the handheld or `idf.py -p COM6 flash monitor` for the S3. Exit with Ctrl+]. Neither project automatically erases NVS on initialization failure.

### Local merged images

The following local outputs are ignored by Git. A fresh clone requires a build. A merged image starts at 0x0 and contains the bootloader, partition table and application. Writing one can overwrite existing NVS settings. Back up important data first. Use framework upload tools for updates that need to preserve data partitions.

| Board | Arduino | ESP-IDF |
|---|---|---|
| ESP32 | `CH340/build/inso-esp32-arduino.bin` | `CH340/build/inso-esp32-idf.bin` |
| S3 N16R8 | `S3/build/inso-esp32s3-arduino.bin` | `S3/build/inso-esp32s3-idf.bin` |

For the ESP-IDF images, check each chip and flash size before running its write command.

```powershell
python -m serial.tools.list_ports -v
python -m esptool --chip esp32 --port COM5 flash-id
python -m esptool --chip esp32 --port COM5 --baud 460800 write-flash 0x0 CH340/build/inso-esp32-idf.bin
python -m esptool --chip esp32s3 --port COM6 flash-id
python -m esptool --chip esp32s3 --port COM6 --baud 460800 write-flash 0x0 S3/build/inso-esp32s3-idf.bin
```

If connection stalls, hold BOOT, tap EN and release BOOT once writing starts. Both S3 builds use [the same partition table](../S3/arduino/Bridge/partitions.csv). Follow [audio setup](Feedback.md) to load the recordings separately.

### STM32F429I Discovery

On Windows, [build-touchgfx.ps1](../STM32/tools/build-touchgfx.ps1) generates code, builds firmware and runs the optional simulator check. It handles paths containing spaces. Connect the ST-Link port and use STM32CubeProgrammer to write and verify the HEX file.

```powershell
.\STM32\tools\build-touchgfx.ps1 -Smoke
```

```powershell
STM32_Programmer_CLI -l stlink
STM32_Programmer_CLI -c port=SWD -w STM32/TouchGFX/build/bin/intflash.hex -v -rst
```

If the CLI is outside PATH, use its full path. For [CubeIDE](../STM32/STM32CubeIDE/.project), restore TouchGFX 4.27.0 using the [build guide](README.md#build-and-verification). Check that `Application/User/inso_uart.c` remains in the project after regeneration. GCC discovers it under Core/Src.

[main.c](../STM32/Core/Src/main.c) calls `InsoUart_Init()` after clock and GPIO setup. [inso_uart.c](../STM32/Core/Src/inso_uart.c) owns UART5 through CMSIS and GPIO HAL, using [AF8 on PD2 and PC12](https://www.st.com/resource/en/datasheet/stm32f429zi.pdf). The [CubeMX project](../STM32/osuBootleg.ioc) leaves UART5 unassigned. Reserve both pins and avoid generating a duplicate interrupt handler.

## 3. Data flow

1. [controller.c](../CH340/idf/main/controller.c) and [Controller.ino](../CH340/arduino/Controller/Controller.ino) require register 0x75 to return 0x70. Failed reads trigger another probe.
2. Every 10 ms the controller reads 14 bytes starting at 0x3B. `inso_pack()` drops the temperature word. At ±2 g and ±250 °/s, divide raw acceleration by 16384 and angular velocity by 131. Each switch accepts the first edge and ignores bounce for 20 ms.
3. The S3 discovers the service and subscribes to [GATT notifications](https://docs.espressif.com/projects/esp-idf/en/latest/esp32/api-guides/ble/get-started/ble-data-exchange.html) via CCCD 0x2902. [bridge.c](../S3/idf/main/bridge.c) and [Bridge.ino](../S3/arduino/Bridge/Bridge.ino) queue up to 16 samples and discard new arrivals if full. Both sides reconnect automatically. UUID filtering provides no authentication. Test with one handheld at a time.
4. The bridge frames samples on UART1 and continues without ACKs. UART0 carries diagnostic logs at 115200 baud.
5. The STM32 RXNE interrupt feeds `inso_parse()`, timestamps valid frames and queues replies. TXE drains a 256-byte FIFO. CRC failures, framing errors and overruns trigger resynchronization. Inspect `frames`, `latest`, `parser.rejected`, `uart_errors` and `busy_replies` in the debugger.

### Packet format

[InsoLink.h](../CH340/InsoLink/src/InsoLink.h) defines service `87a11001-56af-4647-81d1-08a4014210e0` and characteristic `87a11002-56af-4647-81d1-08a4014210e0`. The 20-byte notification fits the default ATT MTU of 23.

| Offset | Bytes | Field |
|---|---:|---|
| 0 | 2 | Little-endian sequence number, wraps after 65535 |
| 2 | 4 | Little-endian handheld uptime in milliseconds |
| 6 | 6 | X/Y/Z acceleration as three big-endian signed 16-bit values |
| 12 | 6 | X/Y/Z gyro in the same format |
| 18 | 1 | Held buttons, bit 0 click and bit 1 recenter |
| 19 | 1 | Newly pressed buttons with the same bit assignments |

Both UART directions use **115200 8N1** and `A5 5A | length | payload | CRC_lo CRC_hi`. CRC-16/CCITT-FALSE covers length and payload with polynomial 0x1021 and initial value 0xFFFF. A two-byte ACK echoes the sequence number. At 100 Hz, motion and ACKs consume 2,500 and 700 bytes/s respectively out of 11,520 bytes/s per direction. A motion frame takes about 2.17 ms on the wire. See [feedback packets](Feedback.md#uart-and-timing) for the other two lengths.

### Controls

[FrontendApplication](../STM32/TouchGFX/gui/src/common/FrontendApplication.cpp) drains up to 24 ordered samples per GUI tick. [AirMouse.hpp](../STM32/TouchGFX/gui/include/gui/common/AirMouse.hpp) rejects old and duplicate samples and integrates negative gyro Z horizontally and negative X vertically at 5 px/° with a 2 °/s dead zone. Adjust the axes for the mounting orientation. Gaps over 50 ms skip motion integration. A queue overflow or 250 ms of silence cancels the gesture. A timeout hides the [cursor](../STM32/TouchGFX/gui/include/gui/common/CursorOverlay.hpp).

- SW1 clicks and releases. Hold it to drag. Double-click to wake or start a song.
- SW2 resets the cursor to (160, 120) once per press and cancels dragging. It wins if both switches are pressed. It does not calibrate gyro bias.
- Physical touch takes priority. Presses shorter than a sample interval or lost in transit can be missed. ACKs confirm receipt only. The STM32 judges events when the GUI processes them.

## 4. Test each connection

| Test | Expected result | If it fails |
|---|---|---|
| Handheld alone | 0x68 or 0x69, increasing sequence, about ±16384 on Z when flat | Check power, SDA/SCL, nCS, AD0 and chip ID. |
| S3 and handheld | About 100 samples/s, changing axes, held values 0/1/2/3 | Hold each button for a full log interval. Check BLE subscriptions. |
| STM32 alone | Black standby screen, double-tap to open Menu, tap the logo then Play | Verify the HEX and test touch before attaching UART. |
| Both UART wires | ACK rate close to send rate | Check TX17 → PD2, PC12 → RX18 and common ground. |
| Cursor | Click, hold, drag, recenter and reconnect work | Verify the latest STM32 build contains the UART handler. |
| S3 peripherals | Preview, score, hit and LED feedback follow game state | Use the [peripheral checklist](Feedback.md#verification). |

Run these host tests from the repository root with GCC.

```powershell
gcc -std=c11 -Wall -Wextra -Werror -O2 -ICH340/InsoLink/src CH340/tests/link.c -o "$env:TEMP/inso-test.exe"
& "$env:TEMP/inso-test.exe"
g++ -std=c++14 -Wall -Wextra -Werror -Wno-missing-field-initializers -O2 -ICH340/InsoLink/src -ISTM32/Core/Inc -ISTM32/TouchGFX/gui/include STM32/tests/air_mouse.cpp -o "$env:TEMP/inso-mouse.exe"
& "$env:TEMP/inso-mouse.exe"
```

See the [changelog](CHANGELOG.md) for completed checks and hardware limitations.
