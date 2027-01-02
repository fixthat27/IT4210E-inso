#pragma once
#include <gui/model/RhythmGame.hpp>
class ModelListener;

class Model {
public:
    enum class Phase { Idle, Select, Entering, Playing, Paused, Results };
    enum class Panel { None, Edit, Options, Mode, Mods };
    enum class Touch { Down, Move, Up, Cancel };
    enum { IntroMs = 420, RowX = 144, RowY = 32, RowStride = 82, RowHeight = 76,
           BarY = 200, PauseX = 288, PauseHeight = 32, ButtonX = 76,
           ButtonY = 58, ButtonStride = 53, ButtonWidth = 168, ButtonHeight = 44 };
    Model();
    void bind(ModelListener* listener) { modelListener = listener; }
    void tick();
    void standby() { clearTaps(); awake = false; }
    bool previewing() const { return state == Phase::Select || (state == Phase::Idle && awake); }
    uint16_t epoch() const { return session; }
    void playbackClock(uint16_t id, uint32_t position, uint32_t arrival);
    void enter(Panel initial);
    void leave();
    bool input(Touch event, int16_t x, int16_t y);
    void clearTaps();
    bool wake(Touch event, int16_t x, int16_t y);
    const OsuBeatmap& selectedMap() const { return osuMaps[selected]; }
    const RhythmGame& game() const { return run; }
    Phase phase() const { return state; }
    Panel panel() const { return dialog; }
    uint32_t introTime() const { return intro; }
    unsigned selection() const { return selected; }
    bool guides() const { return showGuides; }
    unsigned palette() const { return paletteIndex[selected]; }

private:
    ModelListener* modelListener;
    RhythmGame run;
    Phase state = Phase::Idle;
    Panel dialog = Panel::None;
    uint32_t lastMs = 0, intro = 0;
    uint16_t session = 0;
    uint32_t audioMs = 0, audioAt = 0;
    bool synced = false, awake = false;
    Finger finger = {};
    uint8_t selected = 0, paletteIndex[2] = {};
    bool showGuides = true;

    struct Tap {
        int16_t x, y;
        uint32_t ms;
        bool valid;
    } start = {}, prior = {};
    bool tap(Touch event, int16_t x, int16_t y, uint32_t now);
    bool paired(int16_t x, int16_t y, uint32_t now);
    bool choose(int16_t x, int16_t y, uint32_t now);
    void advance(uint32_t now);
    void restart();
    void quit();
};
