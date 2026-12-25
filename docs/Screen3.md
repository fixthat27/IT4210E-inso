# Screen3

## 1. Screen Overview

[Menu](Menu.md) opens this screen in song selection. Double tap a row to start. A single View stays active through the entry animation, gameplay, pause and results. The selected chart and display settings persist in RAM across screen changes.

| Selection | Slider | Pause |
|---|---|---|
| ![Two songs](screenshots/songs.png) | ![Slider and tick](screenshots/long.png) | ![Paused playfield](screenshots/pause.png) |

## 2. Shared Behavior

### Rendering and input

#### Designer

[osuBootleg.touchgfx](../TouchGFX/osuBootleg.touchgfx) retains the name `Screen3`. `stageBackground` is a 320 × 240 Box at (0,0), RGB 12/14/30. The only interaction is `Navigate` from custom action `closeLibrary` to Menu with `ScreenTransitionNone`. No per-note widgets or background bitmaps are generated.

[texts.xml](../TouchGFX/assets/texts/texts.xml) supplies `Body` (Verdana 11), `Strong` (Consolas Bold 15), `Heading` (Consolas Bold 20), `Ranking` (Verdana 40) and `Credit` (Verdana 9). These are 4 bpp bitmap fonts. The variable ASCII labels use glyphs 32–126. Ranking contains the possible grade letters.

#### Source Code

- [Screen3View.hpp](../TouchGFX/gui/include/gui/screen3_screen/Screen3View.hpp) and [Screen3View.cpp](../TouchGFX/gui/src/screen3_screen/Screen3View.cpp) add `stage` above the generated Box. `handleClickEvent()` and `handleDragEvent()` forward LCD coordinates to [Screen3Presenter::input()](../TouchGFX/gui/include/gui/screen3_screen/Screen3Presenter.hpp) and [Model::input()](../TouchGFX/gui/src/model/Model.cpp). `session()` provides read-only state. [deactivate()](../TouchGFX/gui/src/screen3_screen/Screen3Presenter.cpp) calls `Model::leave()`.
- [Stage.hpp](../TouchGFX/gui/include/gui/screen3_screen/Stage.hpp) and [Stage.cpp](../TouchGFX/gui/src/screen3_screen/Stage.cpp) implement a full-screen `Widget`. `Frame::render()` dispatches by `Model::Phase` and draws all rows, dialogs, hit objects, HUD, overlays and result controls. Hit regions are defined by [Model.hpp](../TouchGFX/gui/include/gui/model/Model.hpp) and `Model::input()`. These controls are drawn in C++ and are visible at runtime.
- [Raster.hpp](../TouchGFX/gui/include/gui/common/Raster.hpp) and [Raster.cpp](../TouchGFX/gui/src/common/Raster.cpp) draw disks, rings, arcs, strokes, text and small boxes. They write RGB565 rows directly between `HAL::lockFrameBuffer()` and `unlockFrameBuffer()`. This code assumes the Landscape setting, where the framebuffer is 240 pixels wide and display y runs along memory. `Quadrants` calculates the edge coverage of each radius on first use and keeps it in a 14,336-byte table. Large and translucent boxes still use DMA2D through `LCD::fillRect()`. Text reads the uncompressed 4 bpp glyphs of the fonts above and supports ASCII.
- `Screen3View::handleTickEvent()` calls `Stage::update()` after the Model tick. During play, `Composer` lists every visible part as a `Piece` holding all values that decide its pixels. `invalidateChanges()` compares the list with the previous frame and invalidates the old and new bounds of each part that differs. `DirtyList` merges them into at most four rectangles. Arcs invalidate only their moving ends. A change of phase, panel, song, colour or guide setting redraws everything, as does each frame of the entry animation. Song selection, pause and results draw once and then stay idle.
- [SliderCache.hpp](../TouchGFX/gui/include/gui/screen3_screen/SliderCache.hpp) and [SliderCache.cpp](../TouchGFX/gui/src/screen3_screen/SliderCache.cpp) rasterise a slider body once, when it enters play, into run-length coded rows. Five 4,096-byte slots hold the sliders in play. `slider_cache.cpp` checks that both charts fit. Rerun it after changing charts, because a slider without a slot is drawn without its body.

### Chart data and active objects

#### Designer

The playfield uses the existing RGB565 landscape canvas. The software draws at `(32 + x/2, 24 + y/2)`, covering 256 × 192 logical pixels with 32/24 px margins. There are no music, storyboard or video assets.

#### Source Code

- [OsuBeatmapData.hpp](../TouchGFX/gui/include/gui/model/OsuBeatmapData.hpp) and [OsuBeatmapData.cpp](../TouchGFX/gui/src/model/OsuBeatmapData.cpp) are generated offline by [osu_to_cpp.py](../tools/osu_to_cpp.py). `osuMaps[2]` points to constant tables in internal Flash. [Conversion details](README.md#offline-conversion) include provenance and byte counts.
- [RhythmGame.hpp](../TouchGFX/gui/include/gui/model/RhythmGame.hpp) and [RhythmGame.cpp](../TouchGFX/gui/src/model/RhythmGame.cpp) store `pool[24]` in the statically allocated Model. Each `Active` record occupies 16 bytes, for 384 bytes total. `advance()` admits entries at preempt, preserves order, and compacts the active prefix after the 320 ms hitburst. It subdivides long deltas into steps up to 50 ms. `next` indexes Flash and `used` counts live records. `reset()` clears the cursor, pool, spin, score, time, HP drain remainder and combo colour.
- The earliest unresolved object owns the press. `press()` checks the radius and absolute timing error. A slider or spinner stays locked until its end. Existing combo flags and colour skips drive the numbers and four colours.

## 3. Feature Details

### Song Select and settings

#### Designer

The shared background and fonts serve both orange headers, blue unselected difficulty, white selected difficulty, star, stat card and bottom bar. `closeLibrary` operates Back. The other interactions stay inside Screen3.

#### Source Code

`Frame::library()` shows the mapper, status, duration, BPM, CS, AR, OD, HP and maximum combo. Rows start at X = 144, Y = 32 and 114 and are 76 px high. `Model::choose()` selects the row and uses the [double-tap filter](Standby.md#touch-recognition). Changing rows resets pairing. The first tap on a new row counts toward the pair. `restart()` ignores further taps during the 420 ms ring and fade transition. Gameplay time starts at zero. `play()` shows Get Ready until the first preempt.

The five 64 × 40 regions at Y = 200 provide Back, Mode (Standard), Mods (NoMod), Random and Options. Random uses clock bits and can reselect the same song. `Frame::panel()` draws the active dialog. Edit rotates `paletteIndex` for the selected song. Options toggles `showGuides`. Mode and Mods are informational.

### Circles, sliders and spinners

#### Designer

All geometry uses the shared Stage primitives. No Designer timelines or sprite sheets are involved.

#### Source Code

- `Composer::note()` lists the parts of an object: a shrinking approach ring, numbered circle, 170 ms fade-in and a fading 300/100/50/Miss burst. `Frame::piece()` draws them, with the earliest object last. Optional guide dots lead to the next object of a combo.
- `SliderCache::build()` turns the precomputed polyline into one body with round ends and a two-pixel border. Adjacent samples may share a segment within one screen pixel of deviation. `RhythmGame::ball()` interpolates the full path in constant time. `partTime()` reverses tick positions on return spans. `slider()` checks the head, held finger within twice the hit radius at ticks, repeats and tail. A lost head or part breaks combo. Ticks grant 10, repeats and tail grant 30. The final judgement is 300 for all parts, 100 for at least half, 50 for any remaining nonzero fraction and Miss for none.
- `spinner()` measures angular changes outside a 16 px central dead zone, discards jumps of 90 degrees or more, and ends on the source `end_ms`. The local target is the integer number of turns at `2 + 0.2 × OD` turns per second, minimum one. Completion thresholds are 100%, 90% and 75%. A full turn grants 100 points with another 1,000 for extra turns. This is a single-touch implementation.

### HUD, score and results

#### Designer

The shared fonts render the HUD and [results](screenshots/results.png). Pause occupies the upper right 32 × 32 px. The score and accuracy end before X = 288.

#### Source Code

`Composer::hud()` places HP at the upper left and combo at the lower left. HP starts at 1,000 units, drains while the chart runs and changes with judgements. Zero HP allows play to continue. `judge()` applies NoMod ScoreV1 using `max(0, combo − 1)` before awarding the judgement. `Score::accuracy()` gives hundredths of a percent from 300/100/50/Miss counts. `Score::grade()` uses integer comparisons in descending order.

| Grade | Rule |
|---|---|
| SS | All 300 |
| S | Over 90% 300, under 1% 50 and no misses |
| A | At least 90% 300, or at least 80% with no misses |
| B | At least 80% 300, or over 70% with no misses |
| C | At least 60% 300 |
| D | All other completed runs |

After the last burst, `Frame::results()` shows grade, score, accuracy, best combo and counts. Back and Retry occupy X = 12 and 164, Y = 184, each 144 × 46.

### Pause, Resume, Retry and Quit

#### Designer

These controls use the shared Stage. The black overlay is a Box drawn with alpha 175. There is no screen transition during pause.

#### Source Code

A press at X = 288–319 and Y = 0–31 advances to the input timestamp once, clears held touch and freezes the run. `Frame::pause()` draws Resume, Retry and Quit at X = 76, Y = 58, 111 and 164, each 168 × 44. `Model::advance()` refreshes `lastMs` while paused without advancing the game. Resume rebases on the release timestamp. Retry calls `restart()` including the entry animation. Quit calls `quit()`, clears touch and detaches the chart, preserving the song selection.
