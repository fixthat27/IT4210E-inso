# IT4210E · Inso

Inso runs a standalone TouchGFX rhythm game on an STM32F429I Discovery. An optional ESP32 handheld streams raw motion and two button states through an ESP32-S3. The Discovery drives a cursor from the gyro. SW1 (GPIO16) clicks or drags and SW2 (GPIO17) returns the cursor to (160, 120). The touchscreen remains available.

| Board | Firmware | Role |
|---|---|---|
| [CH340](CH340/) · ESP32 Dev Module | [Arduino](CH340/arduino/Controller/Controller.ino) · [ESP-IDF](CH340/idf/) | Read the MPU-6500 and buttons, publish BLE notifications. CH340 handles USB serial. |
| [S3](S3/) · ESP32-S3 N16R8 | [Arduino](S3/arduino/Bridge/Bridge.ino) · [ESP-IDF](S3/idf/) | Bridge BLE to UART1, drive RGB and OLED, play I²S audio and report playback time. |
| [STM32](STM32/) · F429ZI | [CubeIDE](STM32/STM32CubeIDE/) · [TouchGFX](STM32/TouchGFX/osuBootleg.touchgfx) | Run the game, judge hits, return ACKs and stream scores and playback state. |

Start with the [wiring, build and test guide](docs/Inso.md). See [S3 peripherals, previews and audio setup](docs/Feedback.md) for the optional peripherals. The two ESP boards can use different frameworks. Keep the three directories together because they share the [packet definitions](CH340/InsoLink/src/InsoLink.h).

For the game, see [build instructions and screens](docs/README.md) and the [changelog](docs/CHANGELOG.md). Open [osuBootleg.ioc](STM32/osuBootleg.ioc) in STM32CubeMX to select a different IDE. The default is STM32CubeIDE. The 320 × 240 RGB565 board template uses GCC and STM32CubeProgrammer for flashing from TouchGFX Designer.

The STM32F429I_DISCO_REV_D01 template reserves PE2 for `VSYNC_FREQ`, PE3 for `RENDER_TIME`, PE4 for `FRAME_RATE` and PE5 for `MCU_ACTIVE`.
