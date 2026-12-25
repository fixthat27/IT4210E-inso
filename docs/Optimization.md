# Why drawing is fast

The board refreshes its screen every 15.31 ms. A frame that takes longer appears late, and the game stutters. The first version redrew all 76,800 pixels every frame and calculated every circle and slider from scratch. This page explains what changed.

## Game screen

### Redraw only what changed

[Stage](../TouchGFX/gui/src/screen3_screen/Stage.cpp) lists every visible part of the game: each note, ring, slider, score and bar. It compares the list with the one from the previous frame. Only the areas around parts that differ are redrawn. A frame where nothing moves costs almost nothing, so the song list, pause and results screens are idle once drawn.

The changed areas are merged into at most four rectangles. Eight rectangles, or thin strips around the approach rings, redraw fewer pixels but made the processor do more work in tests.

### Draw shapes directly

TouchGFX's canvas widgets can draw any outline, and calculate it again for every shape in every frame. The game needs only circles, arcs, short lines and text. [Raster](../TouchGFX/gui/src/common/Raster.cpp) writes those straight into the screen buffer. It works out the soft edge of each circle size once and keeps it in a table. One quarter of a circle is enough, because the other three are mirror images.

### Draw each slider once

A slider body is the most expensive shape, but it does not move. [SliderCache](../TouchGFX/gui/src/screen3_screen/SliderCache.cpp) calculates it when it appears and stores each row as a short list of runs, such as "skip 40 pixels, 5 edge pixels, 30 solid pixels". Later frames replay the list. Five slots of 4,096 bytes are enough for both songs.

## Menu

TouchGFX's texture mapper can rotate and tilt images in 3D. The logo only grows and shrinks. [HeartbeatLogo](../TouchGFX/gui/src/menu_screen/HeartbeatLogo.cpp) scales it with simple steps through the image, and skips the transparency check in the solid middle of each row.

## Board settings

| Setting | Change | Reason |
|---|---|---|
| Compiler | `-Os` to `-O2` | Favours speed over size. Flash is only 21% full. |
| SDRAM read burst | Off to on | Lets the memory controller read ahead. A chip erratum limits where data may sit, so the linker checks it. See the [platform notes](README.md#platform-and-runtime-flow). |
| Touch bus (I2C3) | 100 to 400 kHz | The processor waits while it reads the touch controller in every frame. The controller supports 400 kHz. |

## Results

A PC benchmark ran the same input through both versions with the board's screen layout. The numbers are mean PC processor cycles per frame, without DMA2D work.

| Scene | Before | After | Ratio |
|---|---:|---:|---:|
| Bad Apple!! | 3,205k | 53k | 61x |
| RESPAWN!! | 5,405k | 88k | 61x |
| Spinner | 2,459k | 39k | 62x |
| Song start | 1,207k | 124k | 10x |
| Menu logo | 751k | 56k | 13x |

DMA2D writes 74 to 80% fewer pixels in play. The cost is 35,816 bytes of RAM and about 23 KB of Flash. The board will show different ratios. Use the [benchmark guide](Benchmark.md) to measure them.

## Limits

- The drawing code assumes the Landscape setting and RGB565 colours.
- Screen3 text supports ASCII and uncompressed 4 bpp fonts.
- The menu logo must stay 176 × 176 ARGB8888.
- After changing songs, run the [slider cache test](README.md#slider-cache-test). A slider that does not fit is drawn without its body.
