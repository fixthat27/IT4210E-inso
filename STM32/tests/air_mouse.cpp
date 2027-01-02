// Host test for the controller packet -> UART -> GUI action path.
#include <gui/common/AirMouse.hpp>
#include <InsoMotion.h>
#include <cassert>
#include <cstdio>

using Action = AirMouse::Action;

int main()
{
    InsoController pad = {};
    pad.sequence = 65534;
    uint32_t now = 0xfffffff0;
    AirMouse mouse;
    InsoParser rx = {};
    InsoSample sample = {};
    auto send = [&](int sw1, int sw2, int16_t yaw, int16_t pitch, bool touching = false) {
        uint8_t burst[14] = {};
        burst[8] = uint16_t(pitch) >> 8;
        burst[9] = uint8_t(pitch);
        burst[12] = uint16_t(yaw) >> 8;
        burst[13] = uint8_t(yaw);
        uint8_t packet[INSO_SAMPLE_SIZE], frame[INSO_FRAME_SIZE], out[INSO_SAMPLE_SIZE] = {};
        inso_pack(&pad, now, inso_buttons(sw1, sw2), burst, packet);
        now += 10;
        assert(inso_frame(frame, packet, sizeof packet) == sizeof frame);
        for (unsigned i = 0; i < sizeof frame; ++i)
            assert(inso_feed(&rx, frame[i], sizeof out, out) == (i+1 == sizeof frame));
        sample = inso_decode(out);
        return mouse.update(sample, touching);
    };
    const CursorState& p = mouse.cursor;
    assert(!p.visible);
    assert(send(1,1,0,0) == Action::None && p.visible);
    assert(p.x == 160 && p.y == 120);
    assert(send(0,1,-13100,13100) == Action::Press && p.down);
    assert(p.x == 165 && p.y == 115);
    assert(mouse.update(sample, false) == Action::None && p.x == 165);
    assert(send(1,1,-13100,0) == Action::Drag); // bounce and both counters wrap
    assert(p.x == 170 && p.down);
    assert(send(1,1,0,0) == Action::Release && !p.down);
    assert(send(1,0,13100,0) == Action::None && p.x == 160 && p.y == 120);
    assert(send(1,0,13100,0) == Action::None && p.x == 155); // no repeated reset
    assert(send(1,1,0,0) == Action::None);
    assert(send(1,1,0,0) == Action::None);
    assert(send(0,0,0,0) == Action::None && p.x == 160 && !p.down);
    assert(send(0,0,0,0) == Action::None && !p.down);
    assert(send(0,1,0,0) == Action::None && !p.down);
    send(1,1,0,0);
    send(1,1,0,0);
    assert(send(0,1,0,0) == Action::Press);
    assert(send(0,0,0,0) == Action::Cancel && !p.down);
    for (int i = 0; i < 32; ++i) send(1,1,-32768,32767);
    assert(p.x == 319 && p.y == 0);
    for (int i = 0; i < 64; ++i) send(1,1,32767,-32768);
    assert(p.x == 0 && p.y == 239);
    assert(send(0,1,0,0,true) == Action::None && !p.down);
    assert(send(0,1,0,0) == Action::None && !p.down);
    send(1,1,0,0);
    send(1,1,0,0);
    assert(send(0,1,0,0) == Action::Press);
    assert(mouse.disconnect() == Action::Cancel && !p.visible);
    assert(send(0,1,0,0) == Action::None && !p.down && p.x == 160);
    assert(send(1,1,250,-250) == Action::None && p.x == 160 && p.y == 120);
    std::puts("PASS: click, drag, release, recenter, simultaneous keys, touch priority, limits, wrap, reconnect");
}
