# Inso firmware

[Handheld, BLE and UART guide](Inso.md) · [Project layout](../README.md) · [Changelog](CHANGELOG.md)

## STM32 game

The following paths and commands use [STM32/](../STM32/) as the working directory unless otherwise noted. The ESP32 handheld and ESP32-S3 bridge build separately. The Discovery receives telemetry and acknowledges packets even while the game is idle.

Standalone LCD rhythm game for the STM32F429I-DISC1. Double tap the black screen, tap the logo, choose Play and double tap a song. Touch and handheld clicks share the same controls. When a track is loaded, the STM32 game clock follows the S3 playback position. Neither a host connection nor audio is required during play.

| Screen | Current behavior |
|---|---|
| [Standby](Standby.md) | Starts black and filters double taps. |
| [Menu](Menu.md) | Pulsing logo, Play, Edit, Options and Exit. |
| [Screen3](Screen3.md) | Song selection, settings, gameplay, pause and results. |

See the [changelog](CHANGELOG.md) and [documentation guidelines](../skill.md).

## Platform and runtime flow

### Designer

[osuBootleg.touchgfx](../STM32/TouchGFX/osuBootleg.touchgfx) uses TouchGFX Designer 4.27.0, physical size 240 × 320, Landscape orientation, RGB565 and language GB. [texts.xml](../STM32/TouchGFX/assets/texts/texts.xml) defines the labels and fonts. [osuBootleg.ioc](../STM32/osuBootleg.ioc) retains the STM32F429ZIT6 configuration at 180 MHz, LTDC, DMA2D, FMC/SDRAM, I2C3, SPI5 and CRC.

### Source Code

[main.c](../STM32/Core/Src/main.c) initializes the LCD, SDRAM and FreeRTOS. [STM32TouchController.cpp](../STM32/TouchGFX/target/STM32TouchController.cpp) reads the STMPE811. [FrontendApplication.hpp](../STM32/TouchGFX/gui/include/gui/common/FrontendApplication.hpp) retains `model.tick()` followed by the framework's `handleTickEvent()`. Presenters forward input to [Model.cpp](../STM32/TouchGFX/gui/src/model/Model.cpp). `clockMs()` uses `HAL_GetTick()` on target and `steady_clock` in the simulator. The separate smoke build supplies its own deterministic clock. Input also samples time so a press is judged at its event timestamp. Paused wall time is discarded. [InsoUart_Init()](../STM32/Core/Src/inso_uart.c) enables UART5 after TouchGFX pre-initialization. The interrupt publishes a snapshot for [InsoUart_Read()](../STM32/Core/Inc/inso_uart.h) and echoes the sequence to the S3. The GUI reads the ordered sample queue via `InsoUart_Pop()`. See [handheld input](#handheld-input). [S3 feedback](Feedback.md) works with either the handheld or physical touch. Before polling the controller, the application reads the latest audio position. After the model tick it publishes game state through the UART5 transmit queue. Menu and song selection send the selected map’s `preview_ms` for the S3 preview. The STM32 uses its local clock whenever the S3 is absent or has no track.

[TouchGFXGeneratedHAL.cpp](../STM32/TouchGFX/target/generated/TouchGFXGeneratedHAL.cpp) and [TouchGFXHAL.cpp](../STM32/TouchGFX/target/TouchGFXHAL.cpp) reserve two framebuffers and animation storage in `TouchGFX_Framebuffer`. [STM32F429XX_FLASH.ld](../STM32/STM32F429XX_FLASH.ld) places them in SDRAM. The UI state and pool live in the static [FrontendHeap](../STM32/TouchGFX/gui/include/gui/common/FrontendHeap.hpp). CCM stays empty.

## Handheld input

### Designer

The same non-touchable `cursorOverlay` is added at runtime on [Standby](Standby.md), [Menu](Menu.md) and [Screen3](Screen3.md). [CursorOverlay.hpp](../STM32/TouchGFX/gui/include/gui/common/CursorOverlay.hpp) draws a 13 × 13 crosshair with two dark Box arms and a 5 × 5 center. Its mint center turns pink during a click. The View invalidates the old and new cursor bounds. All Designer widgets, assets and transitions stay unchanged.

### Source Code

[FrontendApplication.cpp](../STM32/TouchGFX/gui/src/common/FrontendApplication.cpp) drains up to 24 ordered UART samples before `model.tick()`. [AirMouse.hpp](../STM32/TouchGFX/gui/include/gui/common/AirMouse.hpp) integrates gyro Z and X in landscape coordinates, rejects duplicate and old sequence numbers and handles switch edges. GPIO16 emits press, drag and release events through the same TouchGFX handlers as a physical touch. GPIO17 resets both fractional coordinates once per press. It takes precedence over a simultaneous click and cancels an active drag. Physical touch takes priority. A queue overflow or 250 ms of silence cancels any active remote press. The simulator uses no UART. Only the smoke test injects a visible cursor for [idle](screenshots/circle.png) and [pressed](screenshots/cursor-down.png) captures. See [Inso.md](Inso.md) for tuning and tests.

## Offline conversion

### Designer

No chart data is stored in the Designer file. The song rows and metadata are drawn by [Screen3](Screen3.md). Only the existing UI assets and raster fonts are needed.

### Source Code

The generated tables are included. To regenerate from local files, run these commands from the repository root. The first command converts a pair of user-provided .osu files. The second is an alternative that reads the two .osz archives from `S3/build/18260.osz` and `S3/build/2651862.osz`, builds the firmware and runs the smoke test.

```powershell
python -B STM32/tools/osu_to_cpp.py 65390.osu 5995447.osu --slider-step 8
.\STM32\tools\build-touchgfx.ps1 -ImportMaps -Smoke
```

[osu_to_cpp.py](../STM32/tools/osu_to_cpp.py) uses the Python standard library, reads only chart text and writes [OsuBeatmapData.hpp](../STM32/TouchGFX/gui/include/gui/model/OsuBeatmapData.hpp) and [OsuBeatmapData.cpp](../STM32/TouchGFX/gui/src/model/OsuBeatmapData.cpp). SHA-256 after BOM and newline normalization pins the revisions. Duplicate or modified inputs fail before writing. Order is fixed by ID. Use `--root` for a separate output tree. The `--legacy` flag accepts the old 42152/5986040 pair. The corresponding [S3 audio](Feedback.md) must match the installed chart pair.

- Track 0 is [Bad Apple!! · Normal+](https://osu.ppy.sh/beatmapsets/18260#osu/65390) by ouranhshc, Ranked, 2.31 stars. The v7 chart has no BeatmapID or ApproachRate. AR inherits OD 5.
- Track 1 is [RESPAWN!! (TV Size) · Normal](https://osu.ppy.sh/beatmapsets/2651862#osu/5995447) by bucky, Ranked, 2.17 stars. The v14 chart specifies ID 5995447. Both local files matched the official difficulty checksums. Star ratings and status come from the map pages.

`parse()` reads General, Metadata, Difficulty, TimingPoints, Events and HitObjects. `curve()` and `resample()` handle linear, perfect arc, segmented Bézier and Catmull–Rom paths on the PC. Repeated Bézier controls split pieces. Equal-distance samples trim or extend to the declared length. `convert()` applies timing changes, inherited velocity, pre-v8 tick spacing and the 10 ms end exclusion. It computes combo from the parts, validates against the official totals and picks the initial BPM for these charts. Duration comes from the last object end, rounded to seconds for display. Drain excludes breaks. The [ScoreV1 multiplier](https://osu.ppy.sh/wiki/en/Gameplay/Score/ScoreV1/osu%21) uses the clamped density term `min(16, 8 × count / drainSeconds)`.

| ID | Length | BPM | CS / AR / OD / HP | Radius in osu!px | Preempt | 300 / 100 / 50 | Difficulty | Combo |
|---|---|---:|---|---:|---:|---|---:|---:|
| 65390 | 3:37 | 138 | 3 / 5 / 5 / 3 | 40.98 | 1200 ms | 50 / 100 / 150 ms | 3 | 699 |
| 5995447 | 1:28 | 154 | 1.5 / 6 / 5 / 3.5 | 47.70 | 1050 ms | 50 / 100 / 150 ms | 3 | 310 |

| ID | Circles | Sliders | Spinners | Path points | Timing points | Object B | Slider B | Spinner B | Path B | Timing B | Tables |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| 65390 | 178 | 157 | 1 | 2,433 | 17 | 4,032 | 2,512 | 4 | 9,732 | 272 | 16,552 B |
| 5995447 | 110 | 94 | 0 | 1,213 | 59 | 2,448 | 1,504 | 0 | 4,852 | 944 | 9,748 B |

The tables use 26,300 bytes. Two ARM descriptors use 176 bytes and labels use 127 bytes before string merging and alignment, giving 26,603 bytes. `OsuHitObject` is 12 bytes with four-byte alignment. The generated object file has zero `.data` and `.bss`.

## Files changed for standalone play

### Designer

- [osuBootleg.touchgfx](../STM32/TouchGFX/osuBootleg.touchgfx) and [texts.xml](../STM32/TouchGFX/assets/texts/texts.xml) are the editable inputs.
- Generate Code refreshed `TouchGFX/generated/gui_generated`, `generated/fonts`, `generated/texts` and generated build metadata including `gcc/components.mk`, `STM32CubeIDE/.project`, `STM32CubeIDE/.cproject`, `STM32CubeIDE/.settings/language.settings.xml` and `TouchGFX/simulator/msvs/Application.vcxproj` with its filters.

### Source Code

Handwritten header paths below are relative to [gui/include/gui](../STM32/TouchGFX/gui/include/gui/). Implementations are relative to [gui/src](../STM32/TouchGFX/gui/src/).

| Area | Added or regenerated | Edited |
|---|---|---|
| Application | | `common/FrontendApplication.hpp` |
| Model | `model/OsuBeatmapData.hpp/.cpp`, `model/RhythmGame.hpp/.cpp` | `model/Model.hpp/.cpp` |
| Standby | | `standby_screen/StandbyPresenter.hpp`, `standby_screen/StandbyView.hpp/.cpp` |
| Menu | | `menu_screen/MenuPresenter.hpp`, `menu_screen/MenuView.cpp` |
| Screen3 | `screen3_screen/Stage.hpp/.cpp` | `screen3_screen/Screen3Presenter.hpp/.cpp`, `screen3_screen/Screen3View.hpp/.cpp` |
| Project root | `tools/osu_to_cpp.py`, `tests/gameplay.cpp`, `tests/simulator_smoke.cpp`, `../docs/screenshots/*.png` | `../docs/README.md`, `../docs/CHANGELOG.md`, `../docs/Standby.md`, `../docs/Menu.md`, `../docs/Screen3.md` |

## Build and verification

### Designer

The clone excludes `Middlewares/ST/touchgfx/`, `TouchGFX/generated/` and `TouchGFX/simulator/`. Install TouchGFX 4.27.0. The generator restores the local middleware and generated folders. Run Generate Code after changing the project or texts. The equivalent command from `STM32/TouchGFX/` is `tgfx generate -p osuBootleg.touchgfx`. This refreshes generated GUI classes, assets and the active IDE projects. STM32CubeIDE is selected. IAR and Keil are untested and need their project lists regenerated if selected.

### Source Code

On Windows, run [build-touchgfx.ps1](../STM32/tools/build-touchgfx.ps1) from the repository root. It generates code, builds the board and simulator, and optionally runs the headless smoke test. It defaults to `H:\TouchGFX\4.27.0`. Pass `-TouchGfxRoot` for another installation. It does not flash hardware.

```powershell
.\STM32\tools\build-touchgfx.ps1 -Smoke
```

The generated simulator Makefile rejects spaces in the path. The script temporarily maps the repository root to a free drive letter using `subst` and releases it after the build. For manual builds, use a space-free path and run the following commands from `STM32/TouchGFX/` in a TouchGFX build shell.

```powershell
make -f simulator/gcc/Makefile assets -j8
make -f simulator/gcc/Makefile -j6
make -f ../gcc/Makefile -j6
arm-none-eabi-size build/bin/target.elf
arm-none-eabi-size -A build/bin/target.elf
arm-none-eabi-nm --size-sort -S -C build/bin/target.elf
```

The Windows output is `build/bin/simulator.exe`. The target produces `build/bin/target.elf`, `intflash.hex` and `application.map`. The following figures are from the 2027-01-02 GCC build with UART5 and S3 feedback.

| Region | Capacity B | Used B | Free B | Placement |
|---|---:|---:|---:|---|
| Internal Flash | 2,097,152 | 418,880 | 1,678,272 | `.text` 163,144 and `.rodata` 36,368 plus vectors, fonts, images, metadata, load images and alignment |
| Main SRAM | 196,608 | 91,280 | 105,328 | `.data` 348, `.bss` 85,292, scratch 512, reserved heap/stack 5,124 and alignment 4 |
| CCM | 65,536 | 0 | 65,536 | No CPU data or DMA buffers |
| SDRAM | 8,388,608 | 460,800 | 7,927,808 | Two RGB565 frames at `0xD0000000` and `0xD0025800`, animation storage at `0xD004B000` |

`arm-none-eabi-size` reports aggregate text/data/bss of 418,014 / 860 / 551,216. Its BSS includes the 460,800-byte NOLOAD framebuffer region. Use the map for bank accounting. `ExtFlashSection` starts at `0x08035F90` in internal Flash. `osuMaps` starts at `0x08028ED0`. The 384-byte active pool and 4,800-byte canvas allocation are included in main RAM. Linker headroom does not measure runtime task stack usage.

#### Host regression test

From `STM32/` using a host GCC compiler, run [gameplay.cpp](../STM32/tests/gameplay.cpp) against the actual chart tables.

```powershell
New-Item -ItemType Directory -Force -Path TouchGFX/build | Out-Null
g++ -std=c++14 -Wall -Wextra -Werror -O2 -ITouchGFX/gui/include tests/gameplay.cpp TouchGFX/gui/src/model/Model.cpp TouchGFX/gui/src/model/RhythmGame.cpp TouchGFX/gui/src/model/OsuBeatmapData.cpp -o TouchGFX/build/gameplay-test.exe
.\TouchGFX\build\gameplay-test.exe
```

On TDM-GCC 4.9.2, add `-Wno-missing-field-initializers` for the existing C++14 empty aggregate initializers.

The test covers rejected taps and drags, wraparound, 100 pause/resume/retry/quit cycles, hit boundaries, note lock, missed slider heads, grades and both complete charts with perfect input and all misses. Peak occupancy was 5 and 6 out of 24. No per-run allocation is present in the game or Model. The host test verifies reset behaviour. Measuring the board heap requires hardware.

#### TouchGFX smoke test

After the normal simulator build, run the following commands from `STM32/TouchGFX/`. [simulator_smoke.cpp](../STM32/tests/simulator_smoke.cpp) injects TouchGFX click events with a controlled clock. `RHYTHM_SMOKE` uses separate objects and is absent from the normal simulator and firmware.

```powershell
make -f generated/simulator/gcc/Makefile -j8 build_executable object_output_path=build/smoke/obj simulator_executable=smoke.exe user_cflags=-DRHYTHM_SMOKE ADDITIONAL_SOURCES=../tests/simulator_smoke.cpp
Set-Location build/bin
$env:SDL_VIDEODRIVER='dummy'
$env:SDL_RENDER_DRIVER='software'
$env:SDL_AUDIODRIVER='dummy'
.\smoke.exe
Get-Content smoke.log -Tail 1
Get-Content canvas.log
```

The 389-frame run passed. It checked entry, both song rows, paused time across 90 seconds, resume, retry, quit, results, options, colour editing and menu navigation. The sampled CWR peak was 2,288 bytes with no split warning after segmentation. [Screenshots](screenshots/) are simulator captures. The latest build and simulation ran without flashing the board. Physical touch accuracy, frame rate, on-device memory monitoring and actual panel behaviour remain unverified.
