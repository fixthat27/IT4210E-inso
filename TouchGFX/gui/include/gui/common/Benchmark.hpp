#pragma once
#include <stdint.h>

/**
 * Set to true, then build and debug on the board. The game plays itself for about a minute, prints
 * the frame times to the debugger console and shows them on the LCD. Set back to false to play.
 */
constexpr bool benchmarkMode = false;

namespace touchgfx { class Application; }
class Model;

namespace Benchmark {
/** Game clock. It moves one refresh per frame, so every run draws exactly the same frames. */
uint32_t milliseconds();
/** Sends the scripted touches. Call before the Model tick. */
void tick(touchgfx::Application& app, const Model& model);
/** Records one frame. Returns true once, after the last one, when the report has been printed and drawn. */
bool finished(uint32_t cycles, uint32_t cyclesPerMs);
}
