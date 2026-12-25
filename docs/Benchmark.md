# Board benchmark

The benchmark makes the board play the game by itself for about a minute, then reports how long each frame took. Every run draws the same frames, so you can compare two versions of the code.

## Run it

1. Open `TouchGFX/osuBootleg.touchgfx` in TouchGFX Designer and click **Generate Code**. Git does not store the generated files, so do this once per checkout.
2. In [Benchmark.hpp](../TouchGFX/gui/include/gui/common/Benchmark.hpp), set `benchmarkMode` to `true`.
3. In STM32CubeIDE, start the **osuBootleg Debug** configuration. When it stops at `main`, press **Resume** (F8).
4. Wait about a minute without pausing. Touching the screen has no effect.
5. Read the results in the Console view or on the LCD.
6. Set `benchmarkMode` back to `false` to play.

## Read the results

| Column | Meaning |
|---|---|
| `avg ms` | Mean time per frame. Lower is better. |
| `worst` | Slowest frame. Under 15.31 ms it was ready before the next refresh. |
| `late` | Frames that took longer than one refresh. Aim for 0. |

| Scene | What runs |
|---|---|
| Menu logo | Three heartbeats of the logo |
| Menu opening | The logo and buttons slide |
| Song start | The fade from the song list into the game |
| Bad Apple!! and RESPAWN!! | The first 20 seconds of notes, with some missed on purpose |
| Spinner | The first Bad Apple!! spinner |

## Compare two versions

Run the benchmark on each branch, on the same board and with the same build configuration. Write down the table from each run. Repeat a run if you want to see how much the numbers vary.

## If the console is empty

- Look at the other consoles in the Console view, including the ST-LINK server.
- In **Debug Configurations > Debugger**, check that **Semihosting** is **Enable terminal mode**. The project sets this for STM32CubeIDE 2.2.0. Older versions may not have the option.
- With semihosting off, the program stops at a breakpoint instruction after it draws the results. The LCD still shows them.
- Without a debugger attached, only the LCD shows the results.

## How it works

[Benchmark.cpp](../TouchGFX/gui/src/common/Benchmark.cpp) sends scripted touches and moves the game clock by exactly one refresh per frame. A slow version therefore draws the same frames as a fast one, only later. [TouchGFXHAL.cpp](../TouchGFX/target/TouchGFXHAL.cpp) reads the processor's cycle counter at the refresh and again when the frame and its DMA2D work are complete. The time includes reading the touch controller, but [STM32TouchController.cpp](../TouchGFX/target/STM32TouchController.cpp) ignores real touches. With `benchmarkMode` off, the linker drops the benchmark code.
