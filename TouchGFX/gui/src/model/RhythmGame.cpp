#include <gui/model/RhythmGame.hpp>
#include <math.h>
#include <string.h>

namespace {
constexpr float tau = 6.28318530718f;

bool nearPoint(Finger f, int x, int y, int radius100)
{
    const int dx = f.x - x, dy = f.y - y;
    // Compare at 1/10 screen pixel resolution without squaring large values.
    const int r = (radius100 + 10) / 20;
    return (dx * dx + dy * dy) * 100 <= r * r;
}
}

uint16_t Score::accuracy() const
{
    const unsigned denom = 6u * total();
    const unsigned earned = 6u*n300 + 2u*n100 + n50;
    return denom ? (10000u*earned + denom/2) / denom : 10000;
}

const char* Score::grade() const
{
    const unsigned n = total(), good = 100u * n300;
    if (!n) return "-";
    if (n300 == n) return "SS";
    if (good > 90*n && 100u*n50 < n && !misses) return "S";
    if (good >= 90*n || (good >= 80*n && !misses)) return "A";
    if (good >= 80*n || (good > 70*n && !misses)) return "B";
    if (good >= 60*n) return "C";
    return "D";
}

void RhythmGame::reset(const OsuBeatmap* map)
{
    chart = map;
    used = next = number = drain = time = colour = 0;
    memset(pool, 0, sizeof(pool));
    spin = {};
    score = {};
    score.hp = 1000;
}

void RhythmGame::gainCombo()
{
    ++score.combo;
    if (score.combo > score.best) score.best = score.combo;
}

void RhythmGame::missPart()
{
    score.combo = 0;
    score.hp = score.hp > 35 ? score.hp - 35 : 0;
}

void RhythmGame::judge(Active& a, int value, uint32_t when)
{
    const unsigned combo = score.combo ? score.combo - 1 : 0;
    score.points += value * (25u + combo * chart->difficulty) / 25u;
    if (value == 300) ++score.n300;
    else if (value == 100) ++score.n100;
    else if (value == 50) ++score.n50;
    else ++score.misses;
    if (!(chart->objects[a.index].type_flags & OsuHitObject::Slider)) {
        if (value) gainCombo();
        else score.combo = 0;
    }
    int hp = score.hp + (value == 300 ? 60 : value == 100 ? 25 : value == 50 ? 5 : -130);
    score.hp = hp < 0 ? 0 : hp > 1000 ? 1000 : hp;
    a.result = value;
    a.resolvedAt = when;
}

void RhythmGame::press(Finger finger)
{
    for (unsigned i = 0; i < used; ++i) {
        Active& a = pool[i];
        if (a.resolvedAt) continue;
        // The earliest unfinished object owns the press, even outside its radius.
        const OsuHitObject& obj = chart->objects[a.index];
        const unsigned dt = time < obj.time_ms ? obj.time_ms - time : time - obj.time_ms;
        if ((obj.type_flags & OsuHitObject::Spinner) || a.headChecked || dt > chart->w50 ||
            !nearPoint(finger, x(obj.x), y(obj.y), chart->radius100)) return;
        if (obj.type_flags & OsuHitObject::Slider) {
            a.headChecked = true;
            ++a.collected;
            gainCombo();
        } else {
            judge(a, dt <= chart->w300 ? 300 : dt <= chart->w100 ? 100 : 50, time);
        }
        return;
    }
}

// One-based part index after the head. Reverse spans traverse the same tick positions.
uint32_t RhythmGame::partTime(const OsuSlider& s, unsigned spans, unsigned part)
{
    const unsigned per = s.ticksPerSpan + 1;
    const unsigned span = (part - 1) / per, tick = part % per;
    const unsigned end = (s.duration_ms * (span + 1) + spans/2) / spans;
    if (!tick) return end;
    if (span & 1) return end - ((per - tick)*s.tick_us + 500) / 1000;
    return (s.duration_ms*span + spans/2) / spans + (tick*s.tick_us + 500) / 1000;
}

OsuPoint RhythmGame::ball(const OsuHitObject& obj, uint32_t elapsed) const
{
    const OsuSlider& s = chart->sliders[obj.aux];
    const OsuPoint* p = chart->points + s.first;
    if (elapsed >= s.duration_ms) return p[(obj.slides & 1) ? s.count-1 : 0];
    const unsigned scaled = elapsed * obj.slides;
    unsigned offset = scaled % s.duration_ms;
    if ((scaled / s.duration_ms) & 1) offset = s.duration_ms - offset;
    const unsigned distance = offset * (s.count - 1);
    const unsigned i = distance / s.duration_ms;
    if (i + 1 >= s.count) return p[i];
    const int remainder = distance % s.duration_ms;
    return {int16_t(p[i].x + (p[i+1].x - p[i].x) * remainder / int(s.duration_ms)),
            int16_t(p[i].y + (p[i+1].y - p[i].y) * remainder / int(s.duration_ms))};
}

void RhythmGame::slider(Active& a, const OsuHitObject& obj, Finger f)
{
    const OsuSlider& s = chart->sliders[obj.aux];
    const unsigned elapsed = time - obj.time_ms;
    const unsigned per = s.ticksPerSpan + 1, count = obj.slides * per;
    if (!a.headChecked && (elapsed > chart->w50 || elapsed >= partTime(s, obj.slides, 1))) {
        a.headChecked = true;
        missPart();
    }
    while (a.parts < count) {
        const unsigned due = partTime(s, obj.slides, a.parts + 1);
        if (elapsed < due) break;
        const OsuPoint pos = ball(obj, due);
        ++a.parts;
        if (f.down && nearPoint(f, x(pos.x), y(pos.y), chart->radius100 * 2)) {
            ++a.collected;
            gainCombo();
            score.points += a.parts % per ? 10 : 30;
        } else {
            missPart();
        }
    }
    if (a.parts == count) {
        const unsigned total = count + 1;
        judge(a, a.collected == total ? 300 : a.collected * 2 >= total ? 100 :
              a.collected ? 50 : 0, obj.time_ms + s.duration_ms);
    }
}

unsigned RhythmGame::requiredTurns(const OsuHitObject& obj) const
{
    const unsigned duration = chart->spinners[obj.aux].end_ms - obj.time_ms;
    const unsigned turns = duration * (200 + chart->od10 * 2) / 100000;
    return turns ? turns : 1;
}

void RhythmGame::spinner(Active& a, const OsuHitObject& obj, Finger f)
{
    const unsigned end = chart->spinners[obj.aux].end_ms;
    const int dx = f.x - x(obj.x), dy = f.y - y(obj.y);
    const unsigned required = requiredTurns(obj);
    if (f.down && dx*dx + dy*dy >= 16*16) {
        const float angle = atan2f(float(dy), float(dx));
        if (spin.tracking) {
            float d = angle - spin.previous;
            if (d > tau/2) d -= tau;
            if (d < -tau/2) d += tau;
            const unsigned before = unsigned(spin.radians / tau);
            if (fabsf(d) < tau/4) spin.radians += fabsf(d);
            const unsigned after = unsigned(spin.radians / tau);
            if (after > before) score.points += after > required ? 1100 : 100;
        }
        spin.previous = angle;
        spin.tracking = true;
    } else release();
    if (time >= end) {
        const float progress = spin.radians / (tau * required);
        judge(a, progress >= 1 ? 300 : progress >= .9f ? 100 : progress >= .75f ? 50 : 0, end);
        spin = {};
    }
}

void RhythmGame::update(Active& a, Finger f)
{
    const OsuHitObject& obj = chart->objects[a.index];
    if (time < obj.time_ms) return;
    if (obj.type_flags & OsuHitObject::Slider) slider(a, obj, f);
    else if (obj.type_flags & OsuHitObject::Spinner) spinner(a, obj, f);
    else if (time > obj.time_ms + chart->w50) judge(a, 0, obj.time_ms + chart->w50 + 1);
}

void RhythmGame::advance(uint32_t delta, Finger f)
{
    // Bound catch-up work per iteration even if the GUI missed several VSyncs.
    do {
        const unsigned dt = delta > 50 ? 50 : delta;
        delta -= dt;
        time += dt;
        if (time > chart->objects[0].time_ms && time < chart->end_ms) {
            drain += dt * chart->hp10;
            int lost = drain / 2000;
            drain %= 2000;
            score.hp = score.hp > lost ? score.hp - lost : 0;
        }
        while (next < chart->count && used < Capacity &&
               chart->objects[next].time_ms <= time + chart->preempt_ms) {
            const unsigned flags = chart->objects[next].type_flags;
            if (!next || (flags & OsuHitObject::NewCombo)) {
                if (next) colour = (colour + 1 + ((flags >> 4) & 7)) % 4;
                number = 0;
            }
            Active& a = pool[used++];
            a = {};
            a.index = next++;
            a.number = ++number;
            a.colour = colour;
        }
        unsigned keep = 0;
        for (unsigned i = 0; i < used; ++i) {
            Active& a = pool[i];
            if (!a.resolvedAt) update(a, f);
            if (a.resolvedAt && time - a.resolvedAt >= FadeMs) continue;
            if (i != keep) pool[keep] = a;
            ++keep;
        }
        used = keep;
    } while (delta && !finished());
}
