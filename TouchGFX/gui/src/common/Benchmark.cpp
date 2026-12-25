#include <gui/common/Benchmark.hpp>
#include <gui/model/Model.hpp>
#include <texts/TextKeysAndLanguages.hpp>
#include <touchgfx/Application.hpp>
#include <touchgfx/Color.hpp>
#include <touchgfx/TypedText.hpp>
#include <touchgfx/hal/HAL.hpp>
#include <math.h>
#include <stdio.h>
#include <string.h>

using namespace touchgfx;

namespace {
enum { FrameUs = 15307 }; // 280 x 328 clocks at 6 MHz
enum Scene { Pulse, Opening, Entry, Song1, Spinner, Song2, Scenes, None = Scenes };
const char* const names[Scenes] = {"Menu logo", "Menu opening", "Song start", "Bad Apple!!", "Spinner", "RESPAWN!!"};

struct Result { uint64_t total; uint32_t frames, worst, late; };
Result results[Scenes];
Scene scene = None;
uint32_t clockUs, clockMs = 1000;
int frame;
bool done, held;

void send(Application& app, ClickEvent::ClickEventType type, int x, int y)
{
    app.handleClickEvent(ClickEvent(type, x, y));
}

void tap(Application& app, int x, int y)
{
    send(app, ClickEvent::PRESSED, x, y);
    send(app, ClickEvent::RELEASED, x, y);
}

void letGo(Application& app)
{
    if (held) send(app, ClickEvent::RELEASED, 0, 60);
    held = false;
}

// Hits notes, follows sliders and turns spinners. Every 13th note is missed on purpose.
void play(Application& app, const RhythmGame& g)
{
    static float angle;
    for (unsigned i=0; i<g.used; ++i) {
        const RhythmGame::Active& a = g.pool[i];
        if (a.resolvedAt) continue;
        const OsuHitObject& o = g.chart->objects[a.index];
        if (a.index%13 == 7 || g.time+8 < o.time_ms) break;
        const bool slider = o.type_flags & OsuHitObject::Slider, spinner = o.type_flags & OsuHitObject::Spinner;
        int x = g.x(o.x), y = g.y(o.y);
        if (slider && a.headChecked) {
            const OsuPoint p = g.ball(o, g.time > o.time_ms ? g.time-o.time_ms : 0);
            x = g.x(p.x);
            y = g.y(p.y);
        } else if (spinner) {
            angle += 0.45f;
            if (angle > 6.2831853f) angle -= 6.2831853f;
            x += int(40*cosf(angle));
            y += int(40*sinf(angle));
        }
        if (held && (spinner || (slider && a.headChecked))) {
            app.handleDragEvent(DragEvent(DragEvent::DRAGGED, x, y, x, y));
        } else {
            if (held) send(app, ClickEvent::RELEASED, x, y);
            send(app, ClickEvent::PRESSED, x, y);
            held = true;
        }
        return;
    }
    letGo(app);
}

void skipTo(const RhythmGame& g, uint32_t ms)
{
    if (ms > g.time) clockMs += ms - g.time;
}

uint32_t firstNote(const RhythmGame& g)
{
    const uint32_t lead = g.chart->objects[0].time_ms, early = g.chart->preempt_ms + 100u;
    return lead > early ? lead-early : 0;
}

// Prints through the debugger (semihosting SYS_WRITE0). Without a debugger the breakpoint would crash.
void print(const char* s)
{
#ifdef SIMULATOR
    printf("%s", s);
#else
    if (!(*reinterpret_cast<volatile uint32_t*>(0xE000EDF0) & 1)) return; // DHCSR.C_DEBUGEN
    register int operation asm("r0") = 4;
    register const char* text asm("r1") = s;
    asm volatile("bkpt 0xAB" : "+r"(operation) : "r"(text) : "memory");
#endif
}

void report(uint32_t cyclesPerMs)
{
    enum { Lines = Scenes+3, Width = 40 };
    static char lines[Lines][Width];
    static char all[Lines*(Width+1) + 40];
    snprintf(lines[0], Width, "BENCHMARK    1 refresh = 15.31 ms");
    snprintf(lines[1], Width, "%-13s%7s%8s%7s", "Scene", "avg ms", "worst", "late");
    uint32_t frames = 0, late = 0;
    for (int i=0; i<Scenes; ++i) {
        const Result& r = results[i];
        const unsigned long average = r.frames ? r.total*100 / (uint64_t(r.frames)*cyclesPerMs) : 0;
        const unsigned long worst = uint64_t(r.worst)*100 / cyclesPerMs;
        snprintf(lines[i+2], Width, "%-13s%4lu.%02lu%5lu.%02lu%7lu", names[i], average/100, average%100,
                 worst/100, worst%100, static_cast<unsigned long>(r.late));
        frames += r.frames;
        late += r.late;
    }
    snprintf(lines[Lines-1], Width, "Late frames: %lu of %lu", static_cast<unsigned long>(late),
             static_cast<unsigned long>(frames));

    LCD& lcd = HAL::lcd();
    lcd.fillRect(Rect(0, 0, 320, 240), Color::getColorFromRGB(12, 14, 30), 255);
    strcpy(all, "\n");
    for (int i=0; i<Lines; ++i) {
        Unicode::UnicodeChar text[Width];
        Unicode::fromUTF8(reinterpret_cast<const uint8_t*>(lines[i]), text, Width);
        const colortype colour = i < 2 ? Color::getColorFromRGB(87, 235, 212) : Color::getColorFromRGB(246, 248, 255);
        const LCD::StringVisuals style(TypedText(T_STRONG).getFont(), colour, 255, LEFT, 0, TEXT_ROTATE_0,
                                       TEXT_DIRECTION_LTR, 0);
        lcd.drawString(Rect(16, 14 + i*24, 304, 20), Rect(0, 0, 304, 20), style, text);
        strcat(all, lines[i]);
        strcat(all, "\n");
    }
    HAL::getInstance()->flushDMA();
    HAL::getInstance()->swapFrameBuffers();
    print(all);
}
} // namespace

uint32_t Benchmark::milliseconds() { return clockMs; }

void Benchmark::tick(Application& app, const Model& model)
{
    enum {
        Menu = 20, Open = Menu + 3*42, List = Open + 24, First = List + 10, Play = 20*65, Spin = 260,
        Bad = First + 50, Jump = Bad + Play, Turn = Jump + 26, Leave = Turn + Spin, Second = Leave + 30,
        Respawn = Second + 60, End = Respawn + Play
    };
    clockUs += FrameUs;
    clockMs += clockUs / 1000;
    clockUs %= 1000;
    const RhythmGame& g = model.game();
    switch (frame++) {
    case 4: case 11: tap(app, 160, 120); break;          // wake up
    case Menu: scene = Pulse; break;
    case Open: scene = Opening; tap(app, 160, 120); break;
    case Open+16: scene = None; break;
    case List: tap(app, 255, 35); break;                 // Play
    case First: tap(app, 242, 72); break;                // double tap the first song
    case First+6: scene = Entry; tap(app, 243, 73); break;
    case First+34: scene = None; break;
    case Bad-4: skipTo(g, firstNote(g)); break;
    case Bad: scene = Song1; break;
    case Jump: scene = None; skipTo(g, g.chart->spinners[0].end_ms - 3500); break;
    case Turn: scene = Spinner; break;
    case Leave: scene = None; letGo(app); tap(app, 305, 15); break; // pause
    case Leave+10: tap(app, 160, 186); break;            // quit
    case Second-8: tap(app, 202, 170); break;            // select the second song
    case Second+20-6: tap(app, 202, 170); break;
    case Second+20: tap(app, 202, 170); break;
    case Respawn-4: skipTo(g, firstNote(g)); break;
    case Respawn: scene = Song2; break;
    case End: scene = None; letGo(app); done = true; break;
    default: break;
    }
    if (!done && model.phase() == Model::Phase::Playing) play(app, g);
}

bool Benchmark::finished(uint32_t cycles, uint32_t cyclesPerMs)
{
    if (scene != None) {
        Result& r = results[scene];
        ++r.frames;
        r.total += cycles;
        if (cycles > r.worst) r.worst = cycles;
        if (uint64_t(cycles)*1000 > uint64_t(FrameUs)*cyclesPerMs) ++r.late;
    }
    if (!done) return false;
    report(cyclesPerMs);
    return true;
}
