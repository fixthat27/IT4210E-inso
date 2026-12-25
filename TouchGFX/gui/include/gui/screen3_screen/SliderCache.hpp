#pragma once
#include <gui/model/RhythmGame.hpp>
#include <gui/common/Raster.hpp>

/** Rasterised bodies for the sliders in play. tests/slider_cache.cpp proves both charts fit. */
class SliderCache {
public:
    enum { Slots = 5, Bytes = 4096 };
    /** Drop finished sliders and rasterise newly admitted ones. */
    void update(const RhythmGame& game);
    /** Rasterised body, or null if the slider is not in play */
    const uint8_t* find(unsigned index) const;
    /** Body radius shared by all objects in a chart, in LCD pixels */
    static int radius(const OsuBeatmap& chart) { return (chart.radius100 + 100) / 200; }
    static unsigned build(const OsuBeatmap& chart, const OsuHitObject& object, uint8_t* out, unsigned capacity);

private:
    struct Slot {
        const OsuHitObject* object;
        uint32_t shape[Bytes/4];
    } slots[Slots] = {};
    const OsuBeatmap* chart = nullptr;
};
