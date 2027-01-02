# osuBootleg Changelog

The earlier milestones were reconstructed from the `MyApplication_1` project conversation and checked against the workspace. That project had no Git history for assigning commit SHAs or application versions to the milestones. The latest entry appears first. See [changelog.txt](../STM32/changelog.txt) for board template releases.

## English setup and testing guides

### Designer

No screen, asset or transition changes were needed for the documentation update.

### Source Code

The [setup guide](Inso.md) now covers each board, firmware selection, wiring and staged checks in English. The [feedback guide](Feedback.md) covers previews, hit samples, audio image formats and flash offsets. The [firmware overview](README.md) links both guides.

## 2027-01-02 · Song previews and Dracula hitsound

### Designer

Standby, Menu and Screen3 keep their widgets and transitions. No audio assets were added to Designer.

### Source Code

[Model](../STM32/TouchGFX/gui/src/model/Model.cpp) and [FrontendApplication](../STM32/TouchGFX/gui/src/common/FrontendApplication.cpp) send preview mode with the selected map’s PreviewTime. [Feedback.c](../S3/arduino/Bridge/src/Feedback.c) and [Audio.h](../S3/arduino/Bridge/src/Audio.h) implement looping and fading. The [audio tools](Feedback.md) optionally pack one local hit sample. It replaces synthesized tones. No voice or menu effects are used.

Arduino and ESP-IDF binaries passed partition checks. Verified both preview times in the STM32 HEX and the converted hit PCM against the local Dracula remade by Jolene file. Host gameplay, preview and audio image tests and the TouchGFX smoke test passed. Playback on hardware remains unverified.

## 2027-01-02 · Easier charts, larger circles and outlined cursor

### Designer

Standby, Menu and Screen3 keep their Designer controls and transitions. The shared [cursor](README.md#handheld-input) and [playfield](Screen3.md) are drawn at runtime. Updated the [simulator captures](screenshots/) for both song rows, play, pause and results.

### Source Code

[osu_to_cpp.py](../STM32/tools/osu_to_cpp.py) now reads verified local .osu or .osz files for [Bad Apple!! Normal+](https://osu.ppy.sh/beatmapsets/18260#osu/65390) and [RESPAWN!! Normal](https://osu.ppy.sh/beatmapsets/2651862#osu/5995447). [OsuBeatmapData.cpp](../STM32/TouchGFX/gui/src/model/OsuBeatmapData.cpp) replaces 42152 and 5986040. [prepare_audio.py](../S3/tools/prepare_audio.py) converts matching local recordings for the [existing S3 audio partition](Feedback.md). Audio is excluded from version control.

[RhythmGame::hitRadius()](../STM32/TouchGFX/gui/include/gui/model/RhythmGame.hpp) adds 2 LCD pixels to each rounded radius for both input and [Stage](../STM32/TouchGFX/gui/src/screen3_screen/Stage.cpp) rendering. [CursorOverlay](../STM32/TouchGFX/gui/include/gui/common/CursorOverlay.hpp) grows from 13 to 17 pixels with a 7 px center and outlined arms. The input center stays fixed.

[Gameplay tests](../STM32/tests/gameplay.cpp) passed for perfect and missed runs on both charts, including exact hit boundaries. Max combos were 699 and 310. The generated tables matched across archive and loose-file imports. The ARM build and [389-frame smoke test](../STM32/tests/simulator_smoke.cpp) passed, including both cursor colors. Both local PCM tracks fit the 12 MiB partition. No device was flashed. Audio latency and cursor feel require hardware verification.

## 2027-01-02 · Verify the complete TouchGFX 4.27.0 build

### Designer

Generated the [project](../STM32/TouchGFX/osuBootleg.touchgfx) with the matching 4.27.0 installation. Standby, Menu and Screen3 retain their existing assets, controls and transitions. No project migration was required.

### Source Code

Added [build-touchgfx.ps1](../STM32/tools/build-touchgfx.ps1) to handle paths with spaces and run the optional headless test. Updated the [build instructions](README.md#build-and-verification) and [handheld guide](Inso.md). The GCC firmware and simulator linked successfully. The ELF contains the UART5 interrupt, score publisher and playback clock handler. The simulator passed all 389 frames with a sampled canvas peak of 2,240 bytes. Hardware was not flashed or tested.

## 2027-01-02 · Screen3 score feedback and S3 playback

### Designer

[Screen3](Screen3.md) retains its `stageBackground` Box and runtime `stage`. Standby and Menu keep their controls and transitions. The external OLED uses its own driver. No Designer changes or regeneration were needed for this feature.

### Source Code

[InsoLink.h](../CH340/InsoLink/src/InsoLink.h) adds game state and playback time alongside the existing motion and ACK frames. [UART5](../STM32/Core/Src/inso_uart.c) queues complete outbound frames and separates playback time from input. [FrontendApplication](../STM32/TouchGFX/gui/src/common/FrontendApplication.cpp) publishes [RhythmGame](../STM32/TouchGFX/gui/src/model/RhythmGame.cpp) results. [Model](../STM32/TouchGFX/gui/src/model/Model.cpp) follows fresh audio timestamps and keeps local timing when unavailable.

[Arduino](../S3/arduino/Bridge/Bridge.ino) and [ESP-IDF](../S3/idf/main/bridge.c) share [S3 peripheral drivers](../S3/arduino/Bridge/src/), a [16 MB partition table](../S3/arduino/Bridge/partitions.csv) and the optional [WAV packer](../S3/tools/pack_audio.py). See [wiring and migration instructions](Feedback.md). No recording is bundled. The existing handheld firmware remains compatible.

Arduino-ESP32 3.3.12 and ESP-IDF 6.1 built successfully. Merged images matched the app binaries and partition tables, ending below the audio partition. [Protocol](../CH340/tests/link.c), [feedback](../S3/tests/feedback.c), [WAV](../S3/tests/test_pack_audio.py), [cursor](../STM32/tests/air_mouse.cpp) and [gameplay](../STM32/tests/gameplay.cpp) host tests passed. Mocked UART5 exercised queue wrap and interleaved ACKs. A mock GUI test verified that a click produced a 300-point status. ARM compilation covered main, UART, model, game and chart data. The application check used a stand-in generated base with older framework headers. The complete TouchGFX 4.27.0 build and live board tests, including audio latency and wiring, remain unverified.

## 2027-01-02 · Move handheld switches to GPIO16 and GPIO17

### Designer

The three TouchGFX screens, controls and transitions are unchanged.

### Source Code

[InsoMotion.h](../CH340/InsoLink/src/InsoMotion.h) now assigns SW1 click to GPIO16 and SW2 recenter to GPIO17 on the handheld. This replaces GPIO25 and GPIO26 on modules with both new pins available. [Wiring notes](Inso.md) cover PSRAM restrictions. I²C stays on GPIO21/22. The S3 UART and on-wire button bits are unchanged. Both handheld firmware builds, [pin and protocol tests](../CH340/tests/link.c), pointer tests and gameplay regression passed. Physical pin availability and operation remain unverified.

## 2027-01-02 · Click and recenter the handheld cursor

### Designer

[Standby](Standby.md), [Menu](Menu.md) and [Screen3](Screen3.md) retain the existing Designer project, controls and transitions. Each handwritten View adds the [runtime cursor](README.md#handheld-input) above its controls. Menu keeps the fade above the cursor. No generated files changed.

### Source Code

- Both [Arduino](../CH340/arduino/Controller/Controller.ino) and [ESP-IDF](../CH340/idf/main/controller.c) use [inso_buttons()](../CH340/InsoLink/src/InsoMotion.h) to map GPIO25 to click and GPIO26 to recenter. The BLE and UART formats remain compatible with the existing S3 firmware.
- [UART5](../STM32/Core/Src/inso_uart.c) now queues samples for [FrontendApplication](../STM32/TouchGFX/gui/src/common/FrontendApplication.cpp). [AirMouse](../STM32/TouchGFX/gui/include/gui/common/AirMouse.hpp) tracks gyro motion and button edges. Recenter resets the cursor to (160, 120) and cancels an active drag. [CursorOverlay](../STM32/TouchGFX/gui/include/gui/common/CursorOverlay.hpp) follows that state on each screen.
- Rebuilt both handheld firmware variants. The [protocol](../CH340/tests/link.c), [pointer](../STM32/tests/air_mouse.cpp) and [gameplay](../STM32/tests/gameplay.cpp) host tests passed. Local mock UART tests exercised ordering, timeout, overflow and ACK. ARM GCC compiled the UART driver and main. A local app harness passed a controller double click, a first-note 300 and drag cancellation on recenter. A separate compile check used a stub generated application base and legacy TouchGFX 4.10 headers with the older color API name. The full 4.27 GUI build, screen transitions on hardware and sensor orientation remain unverified.

## 2026-12-31 · Separate board projects and receive motion over UART5

### Designer

Moved the intact [TouchGFX project](../STM32/TouchGFX/osuBootleg.touchgfx) and [CubeMX configuration](../STM32/osuBootleg.ioc) into `STM32/`. [Standby](Standby.md), [Menu](Menu.md) and [Screen3](Screen3.md) keep their widgets, assets, triggers and transitions. No Designer regeneration was needed for the move. The controller does not operate the screens yet.

### Source Code

- Grouped the existing board tree, IDE files, tools and gameplay tests under [STM32](../STM32/). Kept [documentation](README.md) at the root and repaired links.
- [CH340](../CH340/) contains the Arduino and ESP-IDF handheld implementations. [InsoMotion.h](../CH340/InsoLink/src/InsoMotion.h) packs accelerometer, gyro, two buttons, controller uptime and sequence. [S3](../S3/) discovers the BLE service, subscribes and forwards samples on UART1. [InsoLink.h](../CH340/InsoLink/src/InsoLink.h) defines the common packet, CRC and stream decoder.
- [main.c](../STM32/Core/Src/main.c) calls `InsoUart_Init()`. [inso_uart.c](../STM32/Core/Src/inso_uart.c) handles UART5 receive and transmit interrupts, returns sequence numbers and exposes `InsoUart_Read()`. Added its [CubeIDE link](../STM32/STM32CubeIDE/.project). See the [wiring and verification guide](Inso.md).
- Built both ESP targets with ESP-IDF 6.1 and Arduino-ESP32 3.3.12. ARM GCC 14.3 compiled `main.c` and `inso_uart.c` for Cortex-M4. [Protocol tests](../CH340/tests/link.c), a local UART5 register simulation and the [gameplay regression](../STM32/tests/gameplay.cpp) passed. The host C++ build used `-Wno-missing-field-initializers` on TDM-GCC 4.9.2.
- The clone lacks generated TouchGFX sources and the 4.27.0 middleware. The full STM32 link, GUI simulator, flashing, electrical checks, BLE interoperability and on-board timing remain unverified.

## 2026-12-23 · Standalone rhythm game and offline converter

### Designer

[Standby](Standby.md) keeps `Interaction1` and `openMenu`. [Menu](Menu.md) adds `menuBackground` (Box), keeps `osuHeartBeat` (TextureMapper) and `osuLogoButton` (Button), and replaces Back/Quit with the four `ButtonWithLabel` controls `MenuPlayButton`, `MenuEditButton`, `MenuOptionsButton` and `MenuExitButton`. `Navigate` fires on `openLibrary`. [Screen3](Screen3.md) replaces the empty placeholder with `stageBackground` (Box) and a `Navigate` action on `closeLibrary`. Both routes use `ScreenTransitionNone`. Updated [texts.xml](../STM32/TouchGFX/assets/texts/texts.xml) and regenerated GUI, assets and active IDE references with TouchGFX 4.27.0. The shared screen pages record positions, fonts, motion and runtime controls.

### Source Code

- [Model](../STM32/TouchGFX/gui/src/model/Model.cpp) and the Standby, Menu and Screen3 Presenters and Views now handle filtered taps, local timing, song selection, a 420 ms fade, paused time rebasing, reset and return. Standby migrates from its release counter to the shared spatial filter. [FrontendApplication.hpp](../STM32/TouchGFX/gui/include/gui/common/FrontendApplication.hpp) retains the tick order and adds a test-only simulator hook.
- [osu_to_cpp.py](../STM32/tools/osu_to_cpp.py) emitted `OsuBeatmapData.hpp/.cpp` from IDs 42152 and 5986040. [RhythmGame.cpp](../STM32/TouchGFX/gui/src/model/RhythmGame.cpp) manages the fixed pool, judgement and score. [Stage.cpp](../STM32/TouchGFX/gui/src/screen3_screen/Stage.cpp) draws selection, objects, HUD, pause and results. The existing SDRAM arrangement is unchanged.
- [Build and verification](README.md#build-and-verification) records the Windows simulator and ARM GCC links, size and memory map. The default conversion reproduced identical C++ output with reversed file order. Step 12 and duplicate rejection were checked. [Host tests](../STM32/tests/gameplay.cpp) passed perfect and all-miss runs for both charts and 100 lifecycle cycles. [TouchGFX smoke](../STM32/tests/simulator_smoke.cpp) passed with no split draw warnings after bounding canvas arcs. [Captures](screenshots/) were checked visually. No ST-Link was detected. Physical touch and device performance are pending.

## 2026-12-05 · Import the TouchGFX setup into osuBootleg

### Designer

Imported the Standby, Menu, and Screen3 configuration, images, fonts, and text database. Updated the Designer project and template to use the `osuBootleg` name and point to [osuBootleg.ioc](../STM32/osuBootleg.ioc).

### Source Code

Imported the application, generated GUI, simulator, board support, middleware, and toolchain configuration. Updated project references for STM32CubeMX, STM32CubeIDE, IAR, Keil, and the simulator. Translated the project documentation and maintenance instructions into English and updated their links.

TouchGFX Designer 4.27.0 regenerated the GUI and assets. The Windows simulator linked as `simulator.exe`. The STM32F429 firmware linked as `target.elf` and produced `intflash.hex`. The simulator passed a three-second headless startup check. Documentation links and anchors were checked. Interactive simulator and board testing remain pending.

## 2026-12-05 · Review and standardize the documentation

### Designer

Reviewed the screens, widgets, text, and interactions in the Designer project and [texts.xml](../STM32/TouchGFX/assets/texts/texts.xml).

### Source Code

Checked the screen flows against the Views, Presenters, generated classes, hardware configuration, and build outputs. Wrote the [project overview](README.md), [Standby](Standby.md), [Menu](Menu.md), [Screen3](Screen3.md), and this changelog. Added the project [update guidelines](../skill.md) and root [agent instructions](../AGENTS.md). This milestone changed Markdown only.

## 2026-12-05 · Add Back and Quit and expand the Menu button group

### Designer

- Added `MenuBackButton` and `MenuQuitButton` using the same button type and background as `MenuPlayButton`. Aligned them in one column at Y = 39, 95, and 151. The group starts hidden.
- Added the `MenuBack` and `MenuQuit` text IDs to `texts.xml`. Removed the old Menu interactions that revealed Play and moved the logo. These effects now share a C++ state machine.

### Source Code

- Updated `MenuViewBase.hpp/.cpp` for the two new widgets and removed the callbacks and `MoveAnimator` from the deleted interactions. Asset generation refreshed the text keys, language data, and glyphs required by the new labels.
- Added `MenuState`, `menuButtonCallback`, `animationTick`, `fadeOverlay`, `handleButton()`, `setMenuPosition()`, and `setMenuButtonsTouchable()` in `MenuView.hpp/.cpp`. The three buttons share slide and touch behavior. Back centers the logo and closes the group. Quit fades to black over 18 ticks before using the existing route to Standby. The heartbeat continues while the Menu is active.
- The Windows simulator and STM32F429 firmware built and linked successfully at this milestone. Visual and board verification were pending. See [Menu](Menu.md) for the current behavior.

## 2026-12-05 · Make the heartbeat repeat continuously

### Designer

- Removed the four one-shot scale interactions from `osuHeartBeat`. Increased the mapper from **200 × 200** to **216 × 216** to fit the logo at scale 1.20. Moved the widget to **(52, 12)** and offset the image inside it by **(20, 20)** to keep the logo centered.
- Matched the slide destinations for the mapper **(4, 12)** and touch region **(24, 32)**. Those slide interactions later moved into `MenuView`.

### Source Code

- Added the `heartbeat` table, `heartbeatPhase`, `heartbeatTicks`, and per-tick `updateScale()` calls in `MenuView.hpp/.cpp`. The two beats peak at **1.20** and **1.10**, followed by an 18-tick pause before repeating. Slide and scale use independent timing.
- Updated `MenuViewBase.hpp/.cpp` to use `TextureMapper` and removed the generated scale callbacks from the previous milestone. Both the simulator and firmware built successfully at this milestone.

## 2026-12-05 · Prototype the heartbeat in Designer

### Designer

- Added `osuHeartBeat` to the Menu using `Osu-Logo1.png`, with the image and scale origin centered. The first prototype expanded and then contracted the image. A later four-step sequence used scales **1.20 → 1.00 → 1.10 → 1.00**, chained by completion triggers and started after the screen transition.
- Kept `osuLogoButton` as the transparent touch region. Added a slide to the mapper so the image moved with the touch region.

### Source Code

- The prototype in `MenuViewBase.hpp/.cpp` used `AnimationTextureMapper`, `afterTransition()`, and completion callbacks for each step. Each scale was an absolute target. The sequence returned to 1.00 on the last step and stopped.
- Synchronization with audio playback or beat events from an ESP32 was discussed as a proposal and remained unimplemented.

## 2026-12-05 · Add the Standby double tap and reveal Play on the Menu

### Designer

- Removed the test image button `button1` from Standby. Changed the trigger of `Interaction1` to the `openMenu` custom action and kept Menu as its destination.
- Replaced the **240 px**-wide Play button with a **110 × 50** button that starts hidden and removed its tick-driven hide interaction. At this milestone, tapping the logo revealed Play, slid the logo to the left, and moved Play to the right in about **250 ms**.

### Source Code

- Added `tapTicksRemaining`, `handleClickEvent()`, and `handleTickEvent()` in `StandbyView.hpp/.cpp`. Generated `openMenu()` in `StandbyViewBase.cpp`, which called the Menu route in `FrontendApplicationBase.cpp`.
- At this milestone, `MenuViewBase.hpp/.cpp` contained Designer-generated actions for button visibility and motion. Shared C++ logic replaced the motion actions in the Back and Quit milestone.
- Using Play to open Screen3 was proposed. It was still pending when the latest project state was reviewed.

## Initial milestone · Board template and layout prototype

### Designer

- Created the project from the STM32F429I-DISCO template with `Standby`, `Menu`, and `Screen3`. Standby initially used a single tap on `button1` with `wtm.png` to open the Menu. The Menu had a centered logo, a Play button, and prototype interactions for sliding the logo, revealing Play, and hiding Play on a tick. Screen3 was empty.

### Source Code

- CubeMX, the TouchGFX template, and the files in `Core/` and `TouchGFX/target/` provided LCD and touch initialization, FreeRTOS, LTDC, DMA2D, and double buffering in SDRAM. Most initial application Views and Presenters used default scaffolding. See [Platform and runtime flow](README.md#platform-and-runtime-flow).
- In the initial prototype, the tick-driven hide interaction could hide Play again after a logo tap. The Designer configuration and generated code diverged during editing. Later changes fixed the hide behavior and brought the layout back into sync.
