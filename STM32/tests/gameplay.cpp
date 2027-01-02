// Host regression tests. Full-chart playback plus isolated boundary cases.
#include <gui/model/Model.hpp>
#include <cassert>
#include <cstdio>
#include <cmath>
#include <cstdlib>
#include <cstring>

static uint32_t clockValue;
extern "C" uint32_t HAL_GetTick() { return clockValue; }
using T = Model::Touch;
using P = Model::Phase;
static Model m;

static void waitMs(unsigned ms)
{
    clockValue += ms;
    m.tick();
}

static void tap(int x, int y)
{
    m.input(T::Down, x, y);
    waitMs(25);
    m.input(T::Up, x, y);
}

static void preview()
{
    Model local;
    local.standby();
    assert(!local.previewing());
    local.wake(T::Down,160,120);
    assert(!local.wake(T::Up,160,120));
    clockValue += 100;
    local.wake(T::Down,160,120);
    assert(local.wake(T::Up,160,120) && local.previewing());
    local.enter(Model::Panel::None);
    assert(local.previewing() && local.selectedMap().preview_ms == 29159);
    local.input(T::Down,200,135);
    local.input(T::Up,200,135);
    assert(local.previewing() && local.selectedMap().preview_ms == 58962);
    clockValue += 100;
    local.input(T::Down,200,135);
    local.input(T::Up,200,135);
    assert(local.phase()==P::Entering && !local.previewing());
    local.leave();
    assert(local.previewing());
    local.standby();
    assert(!local.previewing());
}

static void audioClock()
{
    m.enter(Model::Panel::None);
    tap(210,70);
    waitMs(100);
    tap(210,70);
    waitMs(Model::IntroMs + 100);
    assert(m.phase() == P::Playing && m.game().time == 100);
    const auto epoch = m.epoch();
    m.playbackClock(epoch, 120, clockValue);
    waitMs(20);
    assert(m.game().time == 125);
    m.playbackClock(epoch, 100, clockValue);
    waitMs(20);
    assert(m.game().time == 140);
    waitMs(160);
    assert(m.game().time == 300);
    m.playbackClock(epoch, 900, clockValue);
    waitMs(20);
    assert(m.game().time == 320);
    tap(303,15);
    waitMs(700);
    tap(150,80);
    assert(m.epoch() != epoch);
    m.playbackClock(epoch, 440, clockValue);
    waitMs(20);
    assert(m.game().time == 340);
    m.leave();
}

static void gestures()
{
    clockValue = 0xffffff00;
    m.enter(Model::Panel::None);
    tap(210, 70);
    tap(210, 70); // bounce
    assert(m.phase() == P::Select);
    waitMs(90);
    tap(280, 70); // too far
    waitMs(355);
    tap(280, 70); // too late
    assert(m.phase() == P::Select);
    m.input(T::Down, 280, 70);
    m.input(T::Move, 180, 70);
    m.input(T::Up, 280, 70);
    waitMs(75);
    tap(280, 70);
    assert(m.phase() == P::Select);
    tap(200, 132); // select a different chart
    waitMs(75);
    tap(200, 75);
    assert(m.phase() == P::Select && m.selection() == 0);
    waitMs(75);
    tap(208, 75);
    assert(m.phase() == P::Entering && !m.game().time);
    tap(208, 75); // a third tap cannot restart the transition
    assert(m.introTime() == 25);
    waitMs(Model::IntroMs - 25);
    assert(m.phase()==P::Playing && !m.game().time);
    unsigned i=0;
    while (!(m.selectedMap().objects[i].type_flags & OsuHitObject::Circle)) ++i;
    const OsuHitObject& obj = m.selectedMap().objects[i];
    waitMs(obj.time_ms);
    tap(RhythmGame::x(obj.x), RhythmGame::y(obj.y));
    assert(m.game().score.n300==1 && m.game().score.combo==1 && (m.game().grades&3)==3);
    for (int i=0; i<100; ++i) {
        const unsigned time = m.game().time;
        tap(303,15);
        waitMs(90000);
        assert(m.phase()==P::Paused && time==m.game().time);
        tap(150,80);
        assert(m.phase()==P::Playing && time==m.game().time);
        waitMs(17);
        assert(time + 17 == m.game().time);
        tap(303,15);
        tap(150,130);
        assert(m.phase()==P::Entering && m.game().score.points==0 && !m.game().score.total() &&
               !m.game().used && !m.game().time && m.game().score.hp==1000 && !m.game().score.combo);
        waitMs(Model::IntroMs+1000);
        tap(303,15);
        tap(150,185);
        assert(m.phase()==P::Select && !m.game().used && !m.game().chart);
        tap(200,75);
        waitMs(100);
        tap(200,75);
        waitMs(Model::IntroMs+1000);
    }
    m.leave();
}

static Finger point(const OsuPoint& p)
{
    return {int16_t(RhythmGame::x(p.x)), int16_t(RhythmGame::y(p.y)), true};
}

static void play(const OsuBeatmap& map)
{
    RhythmGame g;
    g.reset(&map);
    unsigned peak=0;
    for (unsigned i=0; i<map.count; ++i) {
        const OsuHitObject& obj = map.objects[i];
        assert(g.time <= obj.time_ms);
        g.advance(obj.time_ms-g.time, {});
        if (obj.type_flags & OsuHitObject::Spinner) {
            const unsigned end = map.spinners[obj.aux].end_ms;
            while (g.time < end) {
                // Simulate a 5 Hz finger rotation about the real spinner's centre.
                const float angle = float(g.time-obj.time_ms)*0.0314159265f;
                const Finger f = {int16_t(g.x(obj.x)+60*std::cos(angle)), int16_t(g.y(obj.y)+60*std::sin(angle)), true};
                g.advance(end-g.time < 10 ? end-g.time : 10, f);
            }
        } else {
            g.press(point({obj.x,obj.y}));
            if (obj.type_flags & OsuHitObject::Slider) {
                const OsuSlider& s = map.sliders[obj.aux];
                const unsigned parts = obj.slides*(s.ticksPerSpan+1);
                for (unsigned k=1; k<=parts; ++k) {
                    unsigned elapsed = g.partTime(s,obj.slides,k);
                    assert(elapsed+obj.time_ms >= g.time);
                    g.advance(elapsed+obj.time_ms-g.time,point(g.ball(obj,elapsed)));
                }
                assert(g.time==obj.time_ms+s.duration_ms);
            }
        }
        assert(g.score.n300==i+1);
        if (g.used>peak) peak=g.used;
        g.release();
    }
    g.advance(500,{});
    assert(g.finished() && g.score.combo == map.maxCombo && g.score.best==map.maxCombo);
    assert(g.score.accuracy()==10000 && !std::strcmp(g.score.grade(),"SS"));
    std::printf("%u perfect: %u judgements, %u combo, %lu points\n",map.id,g.score.total(),
                g.score.best,(unsigned long)g.score.points);
    g.reset(&map);
    while (!g.finished()) {
        g.advance(16,{});
        if (g.used>peak) peak=g.used;
        assert(g.time < map.end_ms+1000);
    }
    assert(g.score.misses==map.count && !g.score.points && !g.score.combo);
    std::printf("%u all misses: %u, pool peak %u/%u\n",map.id,g.score.misses,peak,g.Capacity);
}

static void scoring()
{
    RhythmGame g;
    for (const OsuBeatmap& source : osuMaps) {
        // Isolate timing and overlap checks from each song's opening pattern.
        OsuBeatmap map = source;
        OsuHitObject notes[4] = {};
        unsigned circle = 0, slider = 0;
        while (!(source.objects[circle].type_flags & OsuHitObject::Circle)) ++circle;
        while (!(source.objects[slider].type_flags & OsuHitObject::Slider)) ++slider;
        for (unsigned k=0; k<3; ++k) {
            notes[k] = source.objects[circle];
            notes[k].time_ms = 1000 + 400*k;
        }
        notes[3] = source.objects[slider];
        notes[3].time_ms = 2200;
        map.objects = notes;
        map.count = 4;
        const OsuHitObject& first = notes[0];
        const unsigned offsets[] = {map.w300,map.w300+1u,map.w100,map.w100+1u,map.w50,map.w50+1u};
        const unsigned expected[] = {300,100,100,50,50,0};
        for (unsigned k=0; k<6; ++k) {
            g.reset(&map);
            g.advance(first.time_ms+offsets[k],{});
            g.press(point({first.x,first.y}));
            assert(g.score.points==expected[k]);
        }
        g.reset(&map);
        g.advance(first.time_ms,{});
        Finger edge = point({first.x,first.y});
        edge.x += g.hitRadius()+1;
        g.press(edge);
        assert(!g.score.total());
        --edge.x;
        g.press(edge);
        assert(g.score.n300==1);
        for (unsigned k=1; k<3; ++k) {
            g.advance(notes[k].time_ms-g.time,{});
            g.press(point({notes[k].x,notes[k].y}));
        }
        assert(g.score.points==900u+12u*map.difficulty && g.score.combo==3);
        const OsuHitObject& head = notes[3];
        const OsuSlider& path = map.sliders[head.aux];
        g.advance(head.time_ms+RhythmGame::partTime(path,head.slides,1)-g.time,{});
        assert(!g.score.combo);
        if (g.time<head.time_ms+path.duration_ms) {
            assert(g.score.total()==3);
            g.advance(head.time_ms+path.duration_ms-g.time,{});
        }
        assert(g.score.misses==1);

        notes[0].x = 128;
        notes[1].x = 384;
        notes[1].time_ms = notes[0].time_ms + map.w50;
        g.reset(&map);
        g.advance(notes[1].time_ms,{});
        g.press(point({notes[1].x,notes[1].y}));
        assert(!g.score.points);
        g.press(point({first.x,first.y}));
        g.press(point({notes[1].x,notes[1].y}));
        assert(g.score.n300==1 && g.score.n50==1);
    }
    Score score={};
    score.n300=91; score.n100=9;
    assert(!std::strcmp(score.grade(),"S"));
    score.n300=90; score.n100=10;
    assert(!std::strcmp(score.grade(),"A"));
    score.n300=80; score.n100=19; score.misses=1;
    assert(!std::strcmp(score.grade(),"B"));
    score.n300=60; score.n100=39;
    assert(!std::strcmp(score.grade(),"C"));
    score.n300=59; score.n100=40;
    assert(!std::strcmp(score.grade(),"D"));
}

int main()
{
    std::printf("Pool %u bytes\n",unsigned(sizeof(RhythmGame::pool)));
    preview();
    audioClock();
    gestures();
    scoring();
    for (const OsuBeatmap& map : osuMaps) play(map);
    std::puts("PASS");
}
