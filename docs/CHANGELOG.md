# osuBootleg Changelog

The earlier milestones were reconstructed from the `MyApplication_1` project conversation and checked against the workspace. That project had no Git history for assigning commit SHAs or application versions to the milestones. The latest entry appears first. See [changelog.txt](../changelog.txt) for board template releases.

## 2026-12-25 · Board benchmark switch

### Designer

No Designer change. The benchmark sends touches through [Standby](Standby.md), [Menu](Menu.md) and [Screen3](Screen3.md) without changing them.

### Source Code

- `benchmarkMode` in [Benchmark.hpp](../TouchGFX/gui/include/gui/common/Benchmark.hpp) makes the board play a fixed script and report average, worst and late frames for six scenes. See the [guide](Benchmark.md).
- [Benchmark.cpp](../TouchGFX/gui/src/common/Benchmark.cpp) holds the script and report. [FrontendApplication.hpp](../TouchGFX/gui/include/gui/common/FrontendApplication.hpp), [Model.cpp](../TouchGFX/gui/src/model/Model.cpp), [TouchGFXHAL.cpp](../TouchGFX/target/TouchGFXHAL.cpp) and [STM32TouchController.cpp](../TouchGFX/target/STM32TouchController.cpp) check the switch. The `osuBootleg Debug` launch turns on semihosting.
- The ARM GCC build linked with the switch on and off. The full script ran on a PC with the board's framebuffer layout and drew the report. The host tests passed with the switch off. Cycle counting and console printing have not been run on a board.

## 2026-12-23 · Standalone rhythm game and offline converter

### Designer

[Standby](Standby.md) keeps `Interaction1` and `openMenu`. [Menu](Menu.md) adds `menuBackground` (Box), keeps `osuHeartBeat` (TextureMapper) and `osuLogoButton` (Button), and replaces Back/Quit with the four `ButtonWithLabel` controls `MenuPlayButton`, `MenuEditButton`, `MenuOptionsButton` and `MenuExitButton`. `Navigate` fires on `openLibrary`. [Screen3](Screen3.md) replaces the empty placeholder with `stageBackground` (Box) and a `Navigate` action on `closeLibrary`. Both routes use `ScreenTransitionNone`. Updated [texts.xml](../TouchGFX/assets/texts/texts.xml) and regenerated GUI, assets and active IDE references with TouchGFX 4.27.0. The shared screen pages record positions, fonts, motion and runtime controls.

### Source Code

- [Model](../TouchGFX/gui/src/model/Model.cpp) and the Standby, Menu and Screen3 Presenters and Views now handle filtered taps, local timing, song selection, a 420 ms fade, paused time rebasing, reset and return. Standby migrates from its release counter to the shared spatial filter. [FrontendApplication.hpp](../TouchGFX/gui/include/gui/common/FrontendApplication.hpp) retains the tick order and adds a test-only simulator hook.
- [osu_to_cpp.py](../tools/osu_to_cpp.py) emitted `OsuBeatmapData.hpp/.cpp` from IDs 42152 and 5986040. [RhythmGame.cpp](../TouchGFX/gui/src/model/RhythmGame.cpp) manages the fixed pool, judgement and score. [Stage.cpp](../TouchGFX/gui/src/screen3_screen/Stage.cpp) draws selection, objects, HUD, pause and results. The existing SDRAM arrangement is unchanged.
- [Build and verification](README.md#build-and-verification) records the Windows simulator and ARM GCC links, size and memory map. The default conversion reproduced identical C++ output with reversed file order. Step 12 and duplicate rejection were checked. [Host tests](../tests/gameplay.cpp) passed perfect and all-miss runs for both charts and 100 lifecycle cycles. [TouchGFX smoke](../tests/simulator_smoke.cpp) passed with no split draw warnings after bounding canvas arcs. [Captures](screenshots/) were checked visually. No ST-Link was detected. Physical touch and device performance are pending.

## 2026-12-05 · Import the TouchGFX setup into osuBootleg

### Designer

Imported the Standby, Menu, and Screen3 configuration, images, fonts, and text database. Updated the Designer project and template to use the `osuBootleg` name and point to [osuBootleg.ioc](../osuBootleg.ioc).

### Source Code

Imported the application, generated GUI, simulator, board support, middleware, and toolchain configuration. Updated project references for STM32CubeMX, STM32CubeIDE, IAR, Keil, and the simulator. Translated the project documentation and maintenance instructions into English and updated their links.

TouchGFX Designer 4.27.0 regenerated the GUI and assets. The Windows simulator linked as `simulator.exe`. The STM32F429 firmware linked as `target.elf` and produced `intflash.hex`. The simulator passed a three-second headless startup check. Documentation links and anchors were checked. Interactive simulator and board testing remain pending.

## 2026-12-05 · Review and standardize the documentation

### Designer

Reviewed the screens, widgets, text, and interactions in the Designer project and [texts.xml](../TouchGFX/assets/texts/texts.xml).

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
