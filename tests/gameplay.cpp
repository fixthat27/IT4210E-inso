// Host regression tests. Every object and path comes from a converted file.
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
    const OsuHitObject& obj = m.selectedMap().objects[0];
    waitMs(obj.time_ms);
    tap(RhythmGame::x(obj.x), RhythmGame::y(obj.y));
    assert(m.game().score.n300==1 && m.game().score.combo==1);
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
    const OsuBeatmap& map = osuMaps[0];
    const OsuHitObject& first = map.objects[0];
    RhythmGame g;
    const unsigned offsets[] = {32,33,76,77,120,121};
    const unsigned expected[] = {300,100,100,50,50,0};
    for (unsigned i=0; i<6; ++i) {
        g.reset(&map);
        g.advance(first.time_ms+offsets[i],{});
        g.press(point({first.x,first.y}));
        assert(g.score.points==expected[i]);
    }
    g.reset(&map);
    for (unsigned i=0; i<3; ++i) {
        const OsuHitObject& o=map.objects[i];
        g.advance(o.time_ms-g.time,{});
        g.press(point({o.x,o.y}));
    }
    assert(g.score.points==960 && g.score.combo==3);
    const OsuHitObject& slider=map.objects[3];
    g.advance(slider.time_ms+map.w50+1-g.time,{});
    assert(!g.score.combo && g.score.total()==3); // missed head, no early final judgement
    const OsuSlider& s=map.sliders[slider.aux];
    g.advance(slider.time_ms+s.duration_ms-g.time,{});
    assert(g.score.misses==1);
    // Two adjacent circles whose windows overlap. Pressing the second is locked out.
    bool tested=false;
    for (unsigned i=1;i<map.count;++i) {
        const OsuHitObject& a=map.objects[i-1];
        const OsuHitObject& b=map.objects[i];
        int dx=b.x-a.x, dy=b.y-a.y;
        if (!(a.type_flags&1) || !(b.type_flags&1) || b.time_ms-a.time_ms>map.w50 || dx*dx+dy*dy<42*42) continue;
        g.reset(&map);
        g.advance(b.time_ms,{});
        g.press(point({b.x,b.y}));
        assert(!g.score.points);
        g.press(point({a.x,a.y}));
        g.press(point({b.x,b.y}));
        assert(g.score.n300==1 && g.score.n50==1);
        tested=true;
        break;
    }
    assert(tested);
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
    gestures();
    scoring();
    for (const OsuBeatmap& map : osuMaps) play(map);
    std::puts("PASS");
}
