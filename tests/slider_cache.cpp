// Host test: every slider rasterises into a cache slot and no moment of either chart needs more slots.
#include <gui/screen3_screen/SliderCache.hpp>
#include <cstdio>
#include <cstdlib>

// Raster.cpp refers to the display driver, which this test never draws to.
namespace touchgfx {
HAL* HAL::instance;
uint16_t* HAL::lockFrameBuffer() { return nullptr; }
void HAL::unlockFrameBuffer() {}
}

static void check(bool ok, const char* what)
{
    if (ok) return;
    std::printf("FAIL %s\n", what);
    std::exit(1);
}

int main()
{
    static uint32_t shape[SliderCache::Bytes/4];
    // Too little room must be refused without writing past it, also for rows with nothing visible.
    const SliderShape::Point paths[][2] = {{{100, -50}, {100, -50}}, {{60, 60}, {200, 150}}};
    for (const auto& path : paths)
        for (unsigned capacity=8; capacity<sizeof(shape); ++capacity) {
            uint8_t* const bytes = reinterpret_cast<uint8_t*>(shape);
            bytes[capacity] = 0xA5;
            check(SliderShape::build(path, 2, 16, bytes, capacity) <= capacity && bytes[capacity] == 0xA5,
                  "encoder wrote past its capacity");
        }
    for (const OsuBeatmap& map : osuMaps) {
        unsigned largest = 0;
        for (unsigned i=0; i<map.count; ++i) {
            if (!(map.objects[i].type_flags & OsuHitObject::Slider)) continue;
            const unsigned size = SliderCache::build(map, map.objects[i], reinterpret_cast<uint8_t*>(shape), sizeof(shape));
            check(size, "slider does not fit a slot");
            if (size > largest) largest = size;
        }
        // Step through the chart. Missed sliders stay in play the longest.
        static RhythmGame game;
        static SliderCache cache;
        game.reset(&map);
        unsigned peak = 0;
        while (!game.finished()) {
            game.advance(15, Finger{0, 0, false});
            cache.update(game);
            unsigned live = 0;
            for (unsigned i=0; i<game.used; ++i) {
                const RhythmGame::Active& a = game.pool[i];
                if (a.resolvedAt || !(map.objects[a.index].type_flags & OsuHitObject::Slider)) continue;
                ++live;
                check(cache.find(a.index), "live slider has no slot");
            }
            if (live > peak) peak = live;
        }
        std::printf("%u: %u sliders, largest %u of %u bytes, peak %u of %u slots\n", unsigned(map.id),
                    unsigned(map.sliderCount), largest, unsigned(SliderCache::Bytes), peak, unsigned(SliderCache::Slots));
    }
    std::puts("PASS");
}
