# osuBootleg

Standalone LCD rhythm game for the STM32F429I-DISC1. Double tap the black screen, tap the logo, choose Play and double tap a song. Timing and input are local. Neither a host connection nor audio is required during play.

| Screen | Current behavior |
|---|---|
| [Standby](Standby.md) | Starts black and filters double taps. |
| [Menu](Menu.md) | Pulsing logo, Play, Edit, Options and Exit. |
| [Screen3](Screen3.md) | Song selection, settings, gameplay, pause and results. |

See the [benchmark guide](Benchmark.md), [why drawing is fast](Optimization.md), [changelog](CHANGELOG.md) and [documentation guidelines](../skill.md).

## Platform and runtime flow

### Designer

[osuBootleg.touchgfx](../TouchGFX/osuBootleg.touchgfx) uses TouchGFX Designer 4.27.0, physical size 240 × 320, Landscape orientation, RGB565 and language GB. [texts.xml](../TouchGFX/assets/texts/texts.xml) defines the labels and fonts. [osuBootleg.ioc](../osuBootleg.ioc) retains the STM32F429ZIT6 configuration at 180 MHz, LTDC, DMA2D, FMC/SDRAM, I2C3, SPI5 and CRC. SDRAM read burst is on. I2C3 runs at 400 kHz, the fast mode the STMPE811 touch controller supports.

### Source Code

[main.c](../Core/Src/main.c) initializes the LCD, SDRAM and FreeRTOS. [STM32TouchController.cpp](../TouchGFX/target/STM32TouchController.cpp) reads the STMPE811. [FrontendApplication.hpp](../TouchGFX/gui/include/gui/common/FrontendApplication.hpp) retains `model.tick()` followed by the framework's `handleTickEvent()`. Presenters forward input to [Model.cpp](../TouchGFX/gui/src/model/Model.cpp). `clockMs()` uses `HAL_GetTick()` on target and `steady_clock` in the simulator. The separate smoke build supplies its own deterministic clock. Input also samples time so a press is judged at its event timestamp. Paused wall time is discarded. There is no added MCU communication, external audio or auxiliary display path.

[TouchGFXGeneratedHAL.cpp](../TouchGFX/target/generated/TouchGFXGeneratedHAL.cpp) and [TouchGFXHAL.cpp](../TouchGFX/target/TouchGFXHAL.cpp) reserve two framebuffers and animation storage in `TouchGFX_Framebuffer`. [STM32F429XX_FLASH.ld](../STM32F429XX_FLASH.ld) places them in SDRAM and stops the link if they pass 2 MB. With read burst on, CPU reads that switch between the 2 MB internal banks of the SDRAM can return wrong data (STM32F42xx errata ES0206, 2.3.15). Keep all SDRAM data in the first bank. The UI state and pool live in the static [FrontendHeap](../TouchGFX/gui/include/gui/common/FrontendHeap.hpp). CCM stays empty.

## Offline conversion

### Designer

No chart data is stored in the Designer file. The song rows and metadata are drawn by [Screen3](Screen3.md). Only the existing UI assets and raster fonts are needed.

### Source Code

Download [42152.osu](https://osu.ppy.sh/osu/42152) and [5986040.osu](https://osu.ppy.sh/osu/5986040) as text files. From the project root run the following command with Python 3.9+ and the paths to those files.

```powershell
python tools/osu_to_cpp.py 42152.osu 5986040.osu --slider-step 8
```

[osu_to_cpp.py](../tools/osu_to_cpp.py) uses only the standard library. Conversion is offline. It writes [OsuBeatmapData.hpp](../TouchGFX/gui/include/gui/model/OsuBeatmapData.hpp) and [OsuBeatmapData.cpp](../TouchGFX/gui/src/model/OsuBeatmapData.cpp). The existing outputs suffice for normal builds. Use `--root` for a separate output tree. A larger `--slider-step` in osu! pixels saves Flash. Step 12 reduced the tables to 32,216 bytes in verification.

The converter pins the two source revisions by SHA-256 after normalizing BOM and newlines. Both raw downloads matched the map pages' checksums on 2026-12-23. Modified or duplicate charts fail before either file is written. To adopt another revision, verify its ID, metadata and combo before updating `CATALOG`.

- [Bad Apple!! · Extra](https://osu.ppy.sh/beatmapsets/10435#osu/42152) uses v6 without BeatmapID or ApproachRate. Its verified file identifies the difficulty. AR inherits OD 8. HP is 7. The requested display value 5.00 and Approved status are retained. The service snapshot listed 4.95572 stars.
- [RESPAWN!! (TV Size) · Insane](https://osu.ppy.sh/beatmapsets/2649053#osu/5986040) uses v14 with BeatmapID 5986040. HP is 5. Ranked and 4.75 stars (4.7541 rounded) come from the matching official entry. The [file format](https://osu.ppy.sh/wiki/en/Client/File_formats/osu_%28file_format%29) omits star rating and status. Neither field is inferred from the notes.

`parse()` reads General, Metadata, Difficulty, TimingPoints, Events and HitObjects. `curve()` and `resample()` handle linear, perfect arc, segmented Bézier and Catmull–Rom paths on the PC. Repeated Bézier controls split pieces. Equal-distance samples trim or extend to the declared length. `convert()` applies timing changes, inherited velocity, pre-v8 tick spacing and the 10 ms end exclusion. It computes combo from the parts, validates against the official totals and picks the initial BPM for these charts. Duration comes from the last object end, rounded to seconds for display. Drain excludes breaks. The [ScoreV1 multiplier](https://osu.ppy.sh/wiki/en/Gameplay/Score/ScoreV1/osu%21) uses the clamped density term `min(16, 8 × count / drainSeconds)`.

| ID | Length | BPM | CS / AR / OD / HP | Radius in osu!px | Preempt | 300 / 100 / 50 | Difficulty | Combo |
|---|---|---:|---|---:|---:|---|---:|---:|
| 42152 | 3:37 | 138 | 5 / 8 / 8 / 7 | 32.01 | 750 ms | 32 / 76 / 120 ms | 5 | 950 |
| 5986040 | 1:27 | 154 | 4 / 9 / 8 / 5 | 36.49 | 600 ms | 32 / 76 / 120 ms | 4 | 558 |

| ID | Circles | Sliders | Spinners | Path points | Timing points | Object B | Slider B | Spinner B | Path B | Timing B | Tables |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| 42152 | 553 | 166 | 2 | 2,667 | 48 | 8,652 | 2,656 | 8 | 10,668 | 768 | 22,752 B |
| 5986040 | 218 | 155 | 0 | 1,839 | 24 | 4,476 | 2,480 | 0 | 7,356 | 384 | 14,696 B |

The tables use 37,448 bytes (36.57 KiB). Two ARM descriptors use 168 bytes and labels use 126 bytes before string merging and alignment, giving 37,742 bytes (36.86 KiB). `OsuHitObject` is 12 bytes with four-byte alignment. The generated object file has zero `.data` and `.bss`.

## Files changed for standalone play

### Designer

- [osuBootleg.touchgfx](../TouchGFX/osuBootleg.touchgfx) and [texts.xml](../TouchGFX/assets/texts/texts.xml) are the editable inputs.
- Generate Code refreshed `TouchGFX/generated/gui_generated`, `generated/fonts`, `generated/texts` and generated build metadata including `gcc/components.mk`, `STM32CubeIDE/.project`, `STM32CubeIDE/.cproject`, `STM32CubeIDE/.settings/language.settings.xml` and `TouchGFX/simulator/msvs/Application.vcxproj` with its filters.

### Source Code

Handwritten header paths below are relative to [gui/include/gui](../TouchGFX/gui/include/gui/). Implementations are relative to [gui/src](../TouchGFX/gui/src/).

| Area | Added or regenerated | Edited |
|---|---|---|
| Application | | `common/FrontendApplication.hpp` |
| Benchmark | `common/Benchmark.hpp/.cpp` | |
| Model | `model/OsuBeatmapData.hpp/.cpp`, `model/RhythmGame.hpp/.cpp` | `model/Model.hpp/.cpp` |
| Standby | | `standby_screen/StandbyPresenter.hpp`, `standby_screen/StandbyView.hpp/.cpp` |
| Menu | `menu_screen/HeartbeatLogo.hpp/.cpp` | `menu_screen/MenuPresenter.hpp`, `menu_screen/MenuView.hpp/.cpp` |
| Shared drawing | `common/Raster.hpp/.cpp` | |
| Screen3 | `screen3_screen/Stage.hpp/.cpp`, `screen3_screen/SliderCache.hpp/.cpp` | `screen3_screen/Screen3Presenter.hpp/.cpp`, `screen3_screen/Screen3View.hpp/.cpp` |
| Project root | `tools/osu_to_cpp.py`, `tests/gameplay.cpp`, `tests/slider_cache.cpp`, `tests/simulator_smoke.cpp`, `docs/screenshots/*.png` | `docs/README.md`, `docs/CHANGELOG.md`, `docs/Standby.md`, `docs/Menu.md`, `docs/Screen3.md` |

## Build and verification

### Designer

Run Generate Code after changing the project or texts. The equivalent command from `TouchGFX/` is `tgfx generate -p osuBootleg.touchgfx`. This refreshes generated GUI classes, assets and the active IDE projects. STM32CubeIDE is selected. IAR and Keil are untested and need their project lists regenerated if selected.

### Source Code

In a TouchGFX build shell from `TouchGFX/` use the commands below.

```powershell
make -f simulator/gcc/Makefile assets -j8
make -f simulator/gcc/Makefile -j6
make -f ../gcc/Makefile -j6
arm-none-eabi-size build/bin/target.elf
arm-none-eabi-size -A build/bin/target.elf
arm-none-eabi-nm --size-sort -S -C build/bin/target.elf
```

The Windows output is `build/bin/simulator.exe`. The target produces `build/bin/target.elf`, `intflash.hex` and `application.map`. The following figures are from the 2026-12-25 GCC build, which compiles with `-O2`.

| Region | Capacity B | Used B | Free B | Placement |
|---|---:|---:|---:|---|
| Internal Flash | 2,097,152 | 449,248 | 1,647,904 | `.text` 182,844 and `.rodata` 47,036 plus vectors, fonts, images, metadata, load images and alignment |
| Main SRAM | 196,608 | 125,824 | 70,784 | `.data` 348, `.bss` 119,840, scratch 512 and reserved heap/stack 5,124 |
| CCM | 65,536 | 0 | 65,536 | No CPU data or DMA buffers |
| SDRAM | 8,388,608 | 460,800 | 7,927,808 | Two RGB565 frames at `0xD0000000` and `0xD0025800`, animation storage at `0xD004B000` |

`arm-none-eabi-size` reports aggregate text/data/bss of 448,382 / 860 / 585,760. Its BSS includes the 460,800-byte NOLOAD framebuffer region. Use the map for bank accounting. `osuMaps` starts at `0x0802DBD0`. Main RAM includes the 384-byte active pool, five slider slots of 4,096 bytes, the 14,336-byte circle table and two lists of visible parts. Linker headroom does not measure runtime task stack usage.

#### Board benchmark

Set `benchmarkMode` to `true` in [Benchmark.hpp](../TouchGFX/gui/include/gui/common/Benchmark.hpp) and debug the project to measure frame times. See the [benchmark guide](Benchmark.md).

#### Host regression test

From the repository root using a host GCC compiler, run [gameplay.cpp](../tests/gameplay.cpp) against the actual chart tables.

```powershell
g++ -std=c++14 -Wall -Wextra -Werror -O2 -ITouchGFX/gui/include tests/gameplay.cpp TouchGFX/gui/src/model/Model.cpp TouchGFX/gui/src/model/RhythmGame.cpp TouchGFX/gui/src/model/OsuBeatmapData.cpp -o TouchGFX/build/gameplay-test.exe
.\TouchGFX\build\gameplay-test.exe
```

The test covers rejected taps and drags, wraparound, 100 pause/resume/retry/quit cycles, hit boundaries, note lock, missed slider heads, grades and both complete charts with perfect input and all misses. Peak occupancy was 9 and 11 out of 24. No per-run allocation is present in the game or Model. The host test verifies reset behaviour. Measuring the board heap requires hardware.

#### Slider cache test

Run [slider_cache.cpp](../tests/slider_cache.cpp) after changing charts or slider drawing. It needs the TouchGFX headers. Replace `<framework>` with the generated `Middlewares/ST/touchgfx/framework`.

```powershell
g++ -std=c++14 -Wall -Wextra -Wno-unused-parameter -Werror -O2 -static -ITouchGFX/gui/include -I<framework>/include tests/slider_cache.cpp TouchGFX/gui/src/common/Raster.cpp TouchGFX/gui/src/screen3_screen/SliderCache.cpp TouchGFX/gui/src/model/RhythmGame.cpp TouchGFX/gui/src/model/OsuBeatmapData.cpp -o TouchGFX/build/slider-cache-test.exe
.\TouchGFX\build\slider-cache-test.exe
```

All 321 sliders fit. The largest takes 3,636 of 4,096 bytes. Both charts peak at four of the five slots.

#### TouchGFX smoke test

After the normal simulator build, run the following commands from `TouchGFX/`. [simulator_smoke.cpp](../tests/simulator_smoke.cpp) injects TouchGFX click events with a controlled clock. `RHYTHM_SMOKE` uses separate objects and is absent from the normal simulator and firmware.

```powershell
make -f generated/simulator/gcc/Makefile -j8 build_executable object_output_path=build/smoke/obj simulator_executable=smoke.exe user_cflags=-DRHYTHM_SMOKE ADDITIONAL_SOURCES=../tests/simulator_smoke.cpp
Set-Location build/bin
$env:SDL_VIDEODRIVER='dummy'
$env:SDL_RENDER_DRIVER='software'
$env:SDL_AUDIODRIVER='dummy'
.\smoke.exe
Get-Content smoke.log -Tail 1
Copy-Item frames.log partial.log
$env:SMOKE_FULL='1'
.\smoke.exe
Remove-Item Env:SMOKE_FULL
fc.exe frames.log partial.log
```

The 389-frame run passed. It checked entry, both song rows, paused time across 90 seconds, resume, retry, quit, results, options, colour editing and menu navigation. `frames.log` holds a hash of each of the 388 frames after the first. The second run redraws the whole screen each tick, and the two logs must match. They matched on 2026-12-25. [Screenshots](screenshots/) are simulator captures. STM32CubeProgrammer reported no ST-Link. Physical touch accuracy, frame rate, on-device memory monitoring and actual panel behaviour remain unverified.
