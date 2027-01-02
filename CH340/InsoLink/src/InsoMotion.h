#pragma once
#include "InsoLink.h"

enum {
    INSO_SDA = 21, INSO_SCL = 22,
    /* Handheld RX2/TX2 used as GPIO. Requires a module with both pins free of PSRAM. */
    INSO_CLICK_PIN = 16, INSO_RECENTER_PIN = 17,
    INSO_I2C_HZ = 100000, INSO_PERIOD_MS = 10, INSO_BURST_SIZE = 14,
    MPU_WHO_AM_I = 0x75, MPU_ID = 0x70, MPU_POWER = 0x6b, MPU_DATA = 0x3b
};

/* Both switches use INPUT_PULLUP. Pass the raw electrical levels. */
static inline uint8_t inso_buttons(int click_level, int recenter_level)
{
    return (uint8_t)((click_level ? 0 : INSO_CLICK) |
                     (recenter_level ? 0 : INSO_RECENTER));
}

/* Wake with PWR_MGMT_1 = 1 and allow the gyro to settle before these writes. */
static const uint8_t inso_settings[][2] = {
    {0x1a, 3},  /* CONFIG: filtered gyro, 1 kHz base */
    {0x19, 9},  /* SMPLRT_DIV: 1000 / (9 + 1) = 100 Hz */
    {0x1b, 0},  /* GYRO_CONFIG: +/-250 degrees/s */
    {0x1c, 0},  /* ACCEL_CONFIG: +/-2 g */
    {0x1d, 3}   /* ACCEL_CONFIG2: filtered acceleration */
};

typedef struct {
    uint16_t sequence;
    uint8_t held;
    uint32_t changed[2];
} InsoController;

/* Poll both switches with the sample clock. Accept the first observed edge,
 * then suppress changes for 20 ms per switch. A held key never auto-repeats.
 * now is controller uptime at the GPIO read, not the BLE delivery time. */
static inline void inso_pack(InsoController *c, uint32_t now, uint8_t down,
                             const uint8_t *burst, uint8_t *out)
{
    uint8_t pressed = 0;
    for (unsigned i = 0; i < 2; ++i) {
        uint8_t bit = (uint8_t)(1u << i);
        if (((c->held ^ down) & bit) && now - c->changed[i] >= 20) {
            c->changed[i] = now;
            c->held ^= bit;
            pressed |= c->held & bit;
        }
    }
    inso_put16(out, c->sequence++);
    inso_put16(out + 2, (uint16_t)now);
    inso_put16(out + 4, (uint16_t)(now >> 16));
    memcpy(out + 6, burst, 6);
    memcpy(out + 12, burst + 8, 6);  /* Skip the two temperature bytes. */
    out[18] = c->held;
    out[19] = pressed;
}
