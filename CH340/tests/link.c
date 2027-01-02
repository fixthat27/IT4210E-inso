/* Host-only. No BLE, MCU headers or actual sensor required. */
#include <assert.h>
#include <stdio.h>
#include "InsoMotion.h"

static void test_sample(void)
{
    assert(INSO_CLICK_PIN == 16 && INSO_RECENTER_PIN == 17);
    assert(inso_buttons(1, 1) == 0);
    assert(inso_buttons(0, 1) == INSO_CLICK);
    assert(inso_buttons(1, 0) == INSO_RECENTER);
    assert(inso_buttons(0, 0) == (INSO_CLICK | INSO_RECENTER));
    InsoController c = {0};
    c.sequence = 65535;
    const uint8_t burst[] = {0x80,0, 0x7f,0xff, 0x40,0, 0xde,0xad, 0,1, 0xff,0xff, 0,0};
    uint8_t packet[INSO_SAMPLE_SIZE];
    inso_pack(&c, 0xfffffff8u, 1, burst, packet);
    InsoSample s = inso_decode(packet);
    assert(s.sequence == 65535 && s.time_ms == 0xfffffff8u);
    assert(s.accel[0] == -32768 && s.accel[1] == 32767 && s.accel[2] == 16384);
    assert(s.gyro[0] == 1 && s.gyro[1] == -1 && s.gyro[2] == 0);
    assert(s.held == 1 && s.pressed == 1);
    inso_pack(&c, 2, 0, burst, packet);  /* bounce across millis wrap */
    s = inso_decode(packet);
    assert(s.sequence == 0 && s.held == 1 && !s.pressed);
    inso_pack(&c, 22, 3, burst, packet);
    assert(packet[18] == 3 && packet[19] == 2);
    inso_pack(&c, 32, INSO_RECENTER, burst, packet);
    assert(packet[18] == INSO_RECENTER && !packet[19]);
    inso_pack(&c, 42, 0, burst, packet);
    assert(!packet[18] && !packet[19]);
    inso_pack(&c, 62, 3, burst, packet);
    assert(packet[18] == 3 && packet[19] == 3);
}

static unsigned feed(InsoParser *rx, const uint8_t *p, unsigned n,
                     uint8_t length, const uint8_t *expected)
{
    unsigned accepted = 0;
    uint8_t out[INSO_SAMPLE_SIZE];
    for (unsigned i = 0; i < n; ++i) {
        if (inso_feed(rx, p[i], length, out)) {
            assert(memcmp(out, expected, length) == 0);
            ++accepted;
        }
        assert(rx->used < length + INSO_OVERHEAD);
    }
    return accepted;
}

static void test_uart(uint8_t length)
{
    InsoParser rx = {{0}, 0, 0};
    uint8_t payload[INSO_SAMPLE_SIZE] = {0x34,0x12,0xa5,0x5a,20,0,1};
    uint8_t frame[INSO_FRAME_SIZE];
    unsigned n = inso_frame(frame, payload, length);
    assert(n == (unsigned)length + INSO_OVERHEAD);
    assert(frame[0] == 0xa5 && frame[1] == 0x5a && frame[2] == length);
    const uint8_t noise[] = {0x31,0xa5,0x5a,0xff,0xa5};
    assert(!feed(&rx, noise, sizeof noise, length, payload));
    assert(feed(&rx, frame, n, length, payload) == 1);
    for (unsigned i = 0; i < n; ++i) {
        frame[i] ^= 1;
        assert(!feed(&rx, frame, n, length, payload));
        frame[i] ^= 1;
        assert(feed(&rx, frame, n, length, payload) == 1);
        /* Lose one byte, then receive a complete good frame immediately. */
        assert(!feed(&rx, frame, i, length, payload));
        assert(!feed(&rx, frame + i + 1, n - i - 1, length, payload));
        assert(feed(&rx, frame, n, length, payload) == 1);
    }
    assert(rx.rejected > 0);
}

int main(void)
{
    assert(inso_crc((const uint8_t *)"123456789", 9) == 0x29b1);
    test_sample();
    test_uart(INSO_SAMPLE_SIZE);
    test_uart(INSO_ACK_SIZE);
    test_uart(INSO_CLOCK_SIZE);
    test_uart(INSO_GAME_SIZE);
    puts("PASS: MPU burst, buttons, rollover, UART data/ACK, CRC and resync");
    return 0;
}
