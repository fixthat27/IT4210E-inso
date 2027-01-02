#pragma once

/* Wire contract v1. Shared by Arduino, ESP-IDF and the STM32 UART interrupt.
 * Encode bytes explicitly: no ABI, padding or alignment assumptions. */
#include <stdint.h>
#include <string.h>

#define INSO_SERVICE_UUID "87a11001-56af-4647-81d1-08a4014210e0"
#define INSO_MOTION_UUID  "87a11002-56af-4647-81d1-08a4014210e0"
/* NimBLE uses the least significant octet first. */
#define INSO_UUID_BYTES(id) 0xe0,0x10,0x42,0x01,0xa4,0x08,0xd1,0x81, \
                            0x47,0x46,0xaf,0x56,(id),0x10,0xa1,0x87

enum {
    /* Bits in both held and pressed. Only CLICK represents a touch. */
    INSO_CLICK = 1u << 0, INSO_RECENTER = 1u << 1,
    INSO_SAMPLE_SIZE = 20, INSO_ACK_SIZE = 2, INSO_OVERHEAD = 5,
    INSO_GAME_SIZE = 19, INSO_CLOCK_SIZE = 6,
    INSO_FRAME_SIZE = INSO_SAMPLE_SIZE + INSO_OVERHEAD,
    INSO_BAUD = 115200, INSO_TX = 17, INSO_RX = 18
};

typedef struct {
    uint16_t sequence;
    uint32_t time_ms;
    int16_t accel[3], gyro[3];
    uint8_t held, pressed;
} InsoSample;

static inline uint16_t inso_u16(const uint8_t *p)
{
    return (uint16_t)(p[0] | ((uint16_t)p[1] << 8));
}

static inline void inso_put16(uint8_t *p, uint16_t n)
{
    p[0] = (uint8_t)n;
    p[1] = (uint8_t)(n >> 8);
}

/* The sensor's signed words are big-endian. Keep them unchanged in transit. */
static inline int16_t inso_axis(const uint8_t *p)
{
    int32_t n = ((int32_t)p[0] << 8) | p[1];
    return (int16_t)(n >= 32768 ? n - 65536 : n);
}

static inline InsoSample inso_decode(const uint8_t *p)
{
    InsoSample s;
    s.sequence = inso_u16(p);
    s.time_ms = inso_u16(p + 2) | ((uint32_t)inso_u16(p + 4) << 16);
    for (int i = 0; i < 3; ++i) {
        s.accel[i] = inso_axis(p + 6 + 2*i);
        s.gyro[i] = inso_axis(p + 12 + 2*i);
    }
    s.held = p[18];
    s.pressed = p[19];
    return s;
}

/* CRC-16/CCITT-FALSE over length and payload, no final XOR. */
static inline uint16_t inso_crc(const uint8_t *p, unsigned length)
{
    uint16_t crc = 0xffff;
    while (length--) {
        crc ^= (uint16_t)*p++ << 8;
        for (int i = 0; i < 8; ++i)
            crc = (uint16_t)((crc << 1) ^ ((crc & 0x8000) ? 0x1021 : 0));
    }
    return crc;
}

enum { INSO_READY, INSO_PLAY, INSO_PAUSE, INSO_RESULT, INSO_PREVIEW };

typedef struct {
    uint16_t epoch; /* Changes on start, retry and resume. */
    uint8_t mode, track;
    /* PREVIEW uses elapsed for the chart's preview start in ms. */
    uint32_t elapsed, points;
    uint16_t combo, accuracy, total;
    uint8_t grades; /* Last four object results, newest in low 2 bits: miss/50/100/300. */
} InsoGame;

static inline uint32_t inso_u32(const uint8_t *p)
{
    return inso_u16(p) | ((uint32_t)inso_u16(p + 2) << 16);
}

static inline void inso_put32(uint8_t *p, uint32_t n)
{
    inso_put16(p, (uint16_t)n);
    inso_put16(p + 2, (uint16_t)(n >> 16));
}

static inline void inso_encode_game(uint8_t *p, const InsoGame *g)
{
    inso_put16(p, g->epoch);
    p[2] = g->mode;
    p[3] = g->track;
    inso_put32(p + 4, g->elapsed);
    inso_put32(p + 8, g->points);
    inso_put16(p + 12, g->combo);
    inso_put16(p + 14, g->accuracy);
    inso_put16(p + 16, g->total);
    p[18] = g->grades;
}

static inline InsoGame inso_decode_game(const uint8_t *p)
{
    InsoGame g = { inso_u16(p), p[2], p[3], inso_u32(p + 4), inso_u32(p + 8),
                   inso_u16(p + 12), inso_u16(p + 14), inso_u16(p + 16), p[18] };
    return g;
}

static inline int inso_length(uint8_t n)
{
    return n == INSO_SAMPLE_SIZE || n == INSO_ACK_SIZE ||
           n == INSO_GAME_SIZE || n == INSO_CLOCK_SIZE;
}

/* The caller owns length+5 bytes. */
static inline unsigned inso_frame(uint8_t *out, const uint8_t *payload, uint8_t length)
{
    if (!inso_length(length)) return 0;
    out[0] = 0xa5;
    out[1] = 0x5a;
    out[2] = length;
    memcpy(out + 3, payload, length);
    inso_put16(out + 3 + length, inso_crc(out + 2, 1 + length));
    return length + INSO_OVERHEAD;
}

typedef struct {
    uint8_t bytes[INSO_FRAME_SIZE];
    uint8_t used;
    uint32_t rejected;
} InsoParser;

/* Feed arbitrary UART fragments one byte at a time. On a damaged frame, retain
 * any possible prefix of the next one, including a lone trailing 0xa5.
 * expected=0 accepts any known type and needs INSO_SAMPLE_SIZE bytes in out.
 * Returns the actual payload length or zero. */
static inline int inso_parse(InsoParser *rx, uint8_t byte, uint8_t expected, uint8_t *out)
{
    uint8_t *p = rx->bytes;
    p[rx->used++] = byte;
    while (rx->used) {
        if (p[0] == 0xa5 && (rx->used < 2 || p[1] == 0x5a) &&
            (rx->used < 3 || (inso_length(p[2]) && (!expected || expected == p[2])))) {
            if (rx->used < 3) return 0;
            uint8_t n = p[2];
            if (rx->used < n + INSO_OVERHEAD) return 0;
            if (inso_crc(p + 2, 1 + n) == inso_u16(p + 3 + n)) {
                memcpy(out, p + 3, n);
                rx->used -= n + INSO_OVERHEAD;
                memmove(p, p + n + INSO_OVERHEAD, rx->used);
                return n;
            }
            ++rx->rejected;
        }
        --rx->used;
        memmove(p, p + 1, rx->used);
    }
    return 0;
}

static inline int inso_feed(InsoParser *rx, uint8_t byte, uint8_t expected, uint8_t *out)
{
    return inso_length(expected) && inso_parse(rx, byte, expected, out);
}
