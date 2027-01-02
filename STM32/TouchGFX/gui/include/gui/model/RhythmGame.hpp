#pragma once
#include <gui/model/OsuBeatmapData.hpp>

struct Finger {
    int16_t x, y;
    bool down;
};

struct Score {
    uint32_t points;
    uint16_t combo, best, n300, n100, n50, misses;
    int16_t hp; // 0..1000
    uint16_t total() const { return n300 + n100 + n50 + misses; }
    uint16_t accuracy() const; // hundredths of a percent
    const char* grade() const;
};

class RhythmGame {
public:
    enum { Capacity = 24, FadeMs = 320 };
    struct Active {
        uint32_t resolvedAt;
        uint16_t index, number, result, parts, collected;
        uint8_t colour;
        bool headChecked;
    };
    struct Spin {
        float radians, previous;
        bool tracking;
    };
    void reset(const OsuBeatmap* chart);
    void advance(uint32_t delta, Finger finger);
    void press(Finger finger);
    void release() { spin.tracking = false; }
    bool finished() const { return chart && next == chart->count && used == 0; }
    const OsuBeatmap* chart;
    Active pool[Capacity];
    uint8_t used, grades; // 4 most recent final judgements, 2 bits each
    Score score;
    Spin spin;
    uint32_t time;
    // Convert chart hundredths to LCD pixels once, with 2 px extra for touch.
    int hitRadius() const { return (chart->radius100 + 100) / 200 + 2; }
    static int x(int coord) { return 32 + coord / 2; }
    static int y(int coord) { return 24 + coord / 2; }
    static uint32_t partTime(const OsuSlider&, unsigned spans, unsigned part);
    OsuPoint ball(const OsuHitObject&, uint32_t elapsed) const;
    unsigned requiredTurns(const OsuHitObject&) const;

private:
    uint16_t next, number, drain;
    uint8_t colour;
    void gainCombo();
    void missPart();
    void judge(Active&, int value, uint32_t when);
    void update(Active&, Finger);
    void slider(Active&, const OsuHitObject&, Finger);
    void spinner(Active&, const OsuHitObject&, Finger);
};
static_assert(sizeof(RhythmGame::Active) == 16, "pool budget");
