#include <gui/model/Model.hpp>
#ifdef SIMULATOR
#include <chrono>
#else
extern "C" uint32_t HAL_GetTick(void);
#endif

#if defined(SIMULATOR) && defined(RHYTHM_SMOKE)
extern uint32_t smokeMilliseconds();
#endif

namespace {
uint32_t clockMs()
{
#if defined(SIMULATOR) && defined(RHYTHM_SMOKE)
    return smokeMilliseconds();
#elif defined(SIMULATOR)
    using namespace std::chrono;
    return uint32_t(duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count());
#else
    return HAL_GetTick();
#endif
}

bool within(int x, int y, int radius) { return x*x + y*y <= radius*radius; }
}

Model::Model() : modelListener(nullptr) { run.reset(nullptr); }

void Model::clearTaps()
{
    start.valid = prior.valid = false;
}

bool Model::tap(Touch event, int16_t x, int16_t y, uint32_t now)
{
    if (event == Touch::Down) {
        start = {x, y, now, true};
        return false;
    }
    if (event == Touch::Cancel || !start.valid || now-start.ms > 260 ||
        !within(x-start.x, y-start.y, 12)) {
        clearTaps();
        return false;
    }
    if (event != Touch::Up) return false;
    start.valid = false;
    return true;
}

bool Model::paired(int16_t x, int16_t y, uint32_t now)
{
    const uint32_t gap = now - prior.ms;
    if (prior.valid && gap < 65) return false;
    if (prior.valid && gap <= 340 && within(x-prior.x, y-prior.y, 18)) {
        clearTaps();
        return true;
    }
    prior = {x, y, now, true};
    return false;
}

bool Model::wake(Touch event, int16_t x, int16_t y)
{
    const uint32_t now = clockMs();
    if (!tap(event, x, y, now) || !paired(x, y, now)) return false;
    awake = true;
    return true;
}

void Model::enter(Panel initial)
{
    quit();
    awake = true;
    dialog = initial;
    lastMs = clockMs();
}

void Model::leave()
{
    quit();
    state = Phase::Idle;
}

void Model::quit()
{
    clearTaps();
    finger = {};
    intro = 0;
    run.reset(nullptr);
    state = Phase::Select;
    dialog = Panel::None;
}

void Model::restart()
{
    clearTaps();
    finger = {};
    ++session;
    synced = false;
    run.reset(&selectedMap());
    state = Phase::Entering;
    intro = 0;
}

void Model::playbackClock(uint16_t id, uint32_t position, uint32_t arrival)
{
    if (state != Phase::Playing || id != session || position > selectedMap().end_ms + 1000) return;
    audioMs = position;
    audioAt = arrival;
    synced = true;
}

void Model::advance(uint32_t now)
{
    uint32_t dt = now - lastMs; // unsigned subtraction handles the HAL counter wrapping
    lastMs = now;
    if (state == Phase::Entering) {
        const uint32_t left = IntroMs - intro;
        if (dt < left) {
            intro += dt;
            return;
        }
        intro = IntroMs;
        dt -= left;
        state = Phase::Playing;
    }
    if (state == Phase::Playing) {
        // Slew toward fresh DMA timestamps. Never rewind or jump past hit windows.
        if (synced && now - audioAt > 150) synced = false;
        if (synced && dt && dt < 200) {
            const int32_t error = int32_t(audioMs + (now - audioAt)) - int32_t(run.time + dt);
            const int32_t limit = int32_t((dt + 3) / 4);
            if (error >= -200 && error <= 200)
                dt += error < -limit ? -limit : error > limit ? limit : error;
        }
        run.advance(dt, finger);
        if (run.finished()) {
            state = Phase::Results;
            finger = {};
            clearTaps();
        }
    }
}

void Model::tick()
{
    if (state != Phase::Idle) advance(clockMs());
}

bool Model::choose(int16_t x, int16_t y, uint32_t now)
{
    if (dialog != Panel::None) {
        clearTaps();
        if (x >= 64 && x < 256 && y >= 112 && y < 155) {
            if (dialog == Panel::Options) showGuides = !showGuides;
            if (dialog == Panel::Edit) paletteIndex[selected] = (paletteIndex[selected] + 1) % 4;
        } else {
            dialog = Panel::None;
        }
        return false;
    }
    if (x >= RowX && y >= RowY && y < RowY + 2*RowStride &&
        (y - RowY) % RowStride < RowHeight) {
        const int row = (y - RowY) / RowStride;
        if (row != selected) {
            selected = row;
            prior.valid = false;
        }
        if (paired(x, y, now)) restart();
        return false;
    }
    clearTaps();
    if (y >= BarY) {
        switch (x / 64) {
        case 0: return true;
        case 1: dialog = Panel::Mode; break;
        case 2: dialog = Panel::Mods; break;
        case 3: selected = ((now ^ (now >> 8) ^ (now >> 17)) & 1); break;
        case 4: dialog = Panel::Options; break;
        }
    }
    return false;
}

bool Model::input(Touch event, int16_t x, int16_t y)
{
    const uint32_t now = clockMs();
    if (state == Phase::Playing && event == Touch::Move && finger.down)
        finger = {x, y, true};
    advance(now);
    if (state == Phase::Playing) {
        if (event == Touch::Down && x >= PauseX && y < PauseHeight) {
            state = Phase::Paused;
            clearTaps();
            finger = {};
            run.release();
        } else if (event == Touch::Down && !finger.down) {
            finger = {x, y, true};
            run.press(finger);
        } else if (event == Touch::Up || event == Touch::Cancel) {
            finger = {};
            run.release();
        }
        return false;
    }
    if (state == Phase::Entering || state == Phase::Idle) return false;
    if (!tap(event, x, y, now)) return false;
    if (state == Phase::Select) return choose(x, y, now);
    if (state == Phase::Paused && x >= ButtonX && x < ButtonX + ButtonWidth &&
        y >= ButtonY && (y-ButtonY) % ButtonStride < ButtonHeight) {
        switch ((y-ButtonY) / ButtonStride) {
        case 0: ++session; synced = false; state = Phase::Playing; break; // lastMs already rebased on this release
        case 1: restart(); break;
        case 2: quit(); break;
        }
    } else if (state == Phase::Results && y >= 184 && y < 230) {
        if (x >= 12 && x < 156) quit();
        if (x >= 164 && x < 308) restart();
    }
    return false;
}
