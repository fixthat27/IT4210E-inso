#pragma once
#include <stdint.h>

struct CursorState {
    int16_t x = 160, y = 120;
    bool visible = false, down = false;
};

#ifndef SIMULATOR
#include "inso_uart.h"

// Logical landscape coordinates. Keep fractional pixels between samples, so
// slow turns still move the pointer. The IMU sends 131 counts per degree/s.
class AirMouse {
public:
    enum class Action { None, Press, Drag, Release, Cancel };
    CursorState cursor;

    Action cancel()
    {
        const bool dragging = cursor.down;
        cursor.down = false;
        return dragging ? Action::Cancel : Action::None;
    }

    Action disconnect()
    {
        cursor.visible = false;
        return cancel();
    }

    Action update(const InsoSample& s, bool touching)
    {
        const bool first = !cursor.visible;
        const uint16_t step = uint16_t(s.sequence - sequence);
        if (!first && (!step || step >= 0x8000)) return Action::None;

        const uint32_t dt = s.time_ms - timeMs;
        const int16_t oldX = cursor.x, oldY = cursor.y;
        // Recover a dropped rising edge from the next held sample. An already
        // held switch on reconnect is not a fresh click.
        const uint8_t edges = first ? s.pressed : uint8_t(s.held & ~held);
        held = s.held;
        timeMs = s.time_ms;
        sequence = s.sequence;
        cursor.visible = true;

        if (first || (edges & INSO_RECENTER)) {
            x = 160 * Scale;
            y = 120 * Scale;
        } else if (dt <= 50) {
            // Board held flat, X horizontal, Z up. Reverse signs here for a
            // different mounting. Discard long gaps rather than extrapolate.
            x = integrate(x, -int32_t(s.gyro[2]), dt, 319);
            y = integrate(y, -int32_t(s.gyro[0]), dt, 239);
        }
        cursor.x = int16_t((x + Scale/2) / Scale);
        cursor.y = int16_t((y + Scale/2) / Scale);

        // Recenter wins a simultaneous press. Cancel an ongoing drag so a
        // release at the center cannot activate an unrelated control.
        if (touching || (edges & INSO_RECENTER)) return cancel();
        if (edges & INSO_CLICK) {
            cursor.down = true;
            return Action::Press;
        }
        if (cursor.down && !(held & INSO_CLICK)) {
            cursor.down = false;
            return Action::Release;
        }
        if (cursor.down && (cursor.x != oldX || cursor.y != oldY)) return Action::Drag;
        return Action::None;
    }

private:
    enum { Scale = 131 * 1000, PixelsPerDegree = 5, DeadZone = 2 * 131 };
    int32_t x = 160 * Scale, y = 120 * Scale;
    uint32_t timeMs = 0;
    uint16_t sequence = 0;
    uint8_t held = 0;

    static int32_t integrate(int32_t pos, int32_t rate, int32_t ms, int32_t limit)
    {
        if (rate >= -DeadZone && rate <= DeadZone) return pos;
        pos += rate * ms * PixelsPerDegree;
        return pos < 0 ? 0 : pos > limit * Scale ? limit * Scale : pos;
    }
};
#endif
