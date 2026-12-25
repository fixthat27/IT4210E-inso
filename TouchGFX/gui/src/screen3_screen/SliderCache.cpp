#include <gui/screen3_screen/SliderCache.hpp>

unsigned SliderCache::build(const OsuBeatmap& chart, const OsuHitObject& object, uint8_t* out, unsigned capacity)
{
    const OsuSlider& s = chart.sliders[object.aux];
    const OsuPoint* points = chart.points + s.first;
    SliderShape::Point path[SliderShape::MaxPoints];
    unsigned count = 0;
    for (unsigned i=0; ; ) {
        if (count == SliderShape::MaxPoints) return 0;
        path[count++] = {int16_t(RhythmGame::x(points[i].x)), int16_t(RhythmGame::y(points[i].y))};
        if (i+1 >= s.count) break;
        // Merge straight runs only if every skipped sample stays within one LCD pixel.
        unsigned j = i+1;
        while (j+1 < s.count && j-i < 4) {
            const int dx = points[j+1].x-points[i].x, dy = points[j+1].y-points[i].y;
            if (dx*dx+dy*dy > 32*32) break;
            const int n = int(j+1-i);
            bool straight = true;
            for (int k=1; k<n; ++k) {
                const int ex = (points[i+k].x-points[i].x)*n - dx*k;
                const int ey = (points[i+k].y-points[i].y)*n - dy*k;
                if (ex*ex + ey*ey > 4*n*n) straight = false;
            }
            if (!straight) break;
            ++j;
        }
        i = j;
    }
    return SliderShape::build(path, count, radius(chart), out, capacity);
}

void SliderCache::update(const RhythmGame& game)
{
    if (chart != game.chart) {
        chart = game.chart;
        for (Slot& slot : slots) slot.object = nullptr;
    }
    if (!chart) return;
    const OsuHitObject* wanted[RhythmGame::Capacity];
    unsigned count = 0;
    for (unsigned i=0; i<game.used; ++i) {
        const OsuHitObject& o = chart->objects[game.pool[i].index];
        if ((o.type_flags & OsuHitObject::Slider) && !game.pool[i].resolvedAt) wanted[count++] = &o;
    }
    for (Slot& slot : slots) {
        bool keep = false;
        for (unsigned i=0; i<count; ++i)
            if (wanted[i] == slot.object) {
                wanted[i] = wanted[--count];
                keep = true;
                break;
            }
        if (!keep) slot.object = nullptr;
    }
    for (Slot& slot : slots) {
        if (!count) break;
        if (slot.object) continue;
        const OsuHitObject* const object = wanted[--count];
        if (build(*chart, *object, reinterpret_cast<uint8_t*>(slot.shape), Bytes)) slot.object = object;
    }
}

const uint8_t* SliderCache::find(unsigned index) const
{
    for (const Slot& slot : slots)
        if (chart && slot.object == chart->objects + index) return reinterpret_cast<const uint8_t*>(slot.shape);
    return nullptr;
}
