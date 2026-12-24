// Test-only scripted TouchGFX events. Use the separate RHYTHM_SMOKE simulator build.
#include <gui/common/FrontendApplication.hpp>
#include <platform/hal/simulator/sdl2/HALSDL2.hpp>
#include <cstdio>
#include <cstdlib>

uint32_t smokeMilliseconds();
static uint32_t now;
uint32_t smokeMilliseconds() { return now; }

void smokeTick(FrontendApplication& app, Model& model)
{
    static int frame;
    static uint32_t paused;
    static FILE* log = std::fopen("smoke.log", "w");
    auto tap = [&](int x,int y) {
        app.handleClickEvent(ClickEvent(ClickEvent::PRESSED, x, y));
        app.handleClickEvent(ClickEvent(ClickEvent::RELEASED, x, y));
    };
    auto shot = [&](const char* name) {
        static_cast<HALSDL2*>(HAL::getInstance())->saveScreenshot(nullptr, const_cast<char*>(name));
    };
    auto check = [&](bool ok) {
        if (!ok) {
            std::fprintf(log, "FAIL at frame %d\n", frame);
            std::fclose(log);
            std::exit(1);
        }
    };
    if (!frame) std::freopen("canvas.log", "w", stdout);
    now += 20;
    const RhythmGame& g = model.game();
    std::fprintf(log, "%d %d %lu %u\n", frame, int(model.phase()), (unsigned long)g.time, g.used);
    std::fflush(log);
    switch (frame++) {
    case 5: case 12: tap(160,120); break;
    case 20: tap(160,120); break;
    case 41: shot("menu.bmp"); tap(255,35); break;
    case 47: check(model.phase() == Model::Phase::Select); shot("songs.bmp"); tap(242,72); break;
    case 54: check(model.phase() == Model::Phase::Select); tap(243,73); break;
    case 59: check(model.phase() == Model::Phase::Entering); break;
    case 86: check(model.phase() == Model::Phase::Playing); shot("intro.bmp"); break;
    case 135: shot("circle.bmp"); break;
    case 142: tap(g.x(g.chart->objects[0].x),g.y(g.chart->objects[0].y)); break;
    case 180: check(g.score.n300==1); shot("slider.bmp"); tap(305,15); paused=g.time; break;
    case 183: check(model.phase()==Model::Phase::Paused); shot("pause.bmp"); now+=90000; break;
    case 187: check(g.time==paused); tap(160,78); check(g.time==paused); break;
    case 189: check(g.time==paused+20); tap(305,15); break;
    case 192: tap(160,133); break;
    case 196: check(model.phase()==Model::Phase::Entering && !g.used && !g.time && !g.score.total()); break;
    case 218: {
        for (unsigned i=0; i<g.chart->count; ++i) {
            const OsuHitObject& o = g.chart->objects[i];
            if ((o.type_flags & 2) && g.chart->sliders[o.aux].count >= 50) {
                now += o.time_ms - g.time + 110;
                break;
            }
        }
        break;
    }
    case 221: shot("long.bmp"); now += g.chart->spinners[0].end_ms - g.time - 1100; break;
    case 224: shot("spinner.bmp"); now += g.chart->end_ms - g.time + 600; break;
    case 227: check(model.phase()==Model::Phase::Results && g.score.misses==721); shot("results.bmp"); tap(80,206); break;
    case 229: tap(202,170); break;
    case 235: shot("second.bmp"); tap(202,170); break;
    case 260: now+=2950; break;
    case 264: check(model.selection()==1 && model.phase()==Model::Phase::Playing); shot("curve.bmp"); tap(305,15); break;
    case 266: tap(120,182); break;
    case 269: check(model.phase()==Model::Phase::Select && !g.used && !g.chart); tap(25,220); break;
    case 274: check(model.phase()==Model::Phase::Idle); tap(160,120); break;
    case 294: tap(250,146); break;
    case 299: check(model.panel()==Model::Panel::Options); shot("settings.bmp"); tap(160,128); break;
    case 301: check(!model.guides()); tap(150,175); break;
    case 303: tap(20,220); break;
    case 308: tap(160,120); break;
    case 327: tap(270,89); break;
    case 333: check(model.panel()==Model::Panel::Edit); tap(160,129); break;
    case 335: check(model.palette()==1); tap(160,175); break;
    case 337: tap(16,220); break;
    case 341: tap(160,120); break;
    case 360: tap(270,206); break;
    case 388:
        check(model.phase()==Model::Phase::Idle);
        std::fprintf(log, "PASS\n");
        std::fclose(log);
        std::exit(0);
    }
}
