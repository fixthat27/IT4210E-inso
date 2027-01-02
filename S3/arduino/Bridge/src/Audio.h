#pragma once
#include "InsoLink.h"


enum { SAMPLE_HZ = 16000, BLOCK = 80, HEADER_SIZE = 32 };
typedef struct { uint32_t offset, samples; } Track;

static inline Track find_track(const uint8_t *header, unsigned index, uint32_t size)
{
    const Track empty = {0, 0};
    const unsigned slots = !memcmp(header, "INSOPCM2", 8) ? 3 :
                           !memcmp(header, "INSOPCM1", 8) ? 2 : 0;
    if (index >= slots) return empty;
    const uint8_t *entry = header + 8 + 8 * index;
    Track t = {inso_u32(entry), inso_u32(entry + 4)};
    if (t.offset < 8 + slots * 8 || t.offset > size || (t.offset & 1) ||
        t.samples > (size - t.offset) / 2) return empty;
    return t;
}

static inline unsigned new_grades(const InsoGame *old, const InsoGame *next)
{
    if (old->mode != INSO_PLAY || next->mode == INSO_READY || next->mode == INSO_PREVIEW ||
        old->epoch != next->epoch ||
        old->track != next->track || next->total <= old->total) return 0;
    unsigned count = next->total - old->total;
    return count > 4 ? 4 : count;
}

enum { FADE = SAMPLE_HZ * 3 / 10, PREVIEW_LENGTH = SAMPLE_HZ * 20, VOICES = 4 };

typedef struct {
    unsigned track;
    uint32_t first, length, pos, gain;
} Preview;

static inline void preview_step(Preview *p, const InsoGame *game, const Track songs[2])
{
    const int enabled = game->mode == INSO_PREVIEW && game->track < 2;
    uint32_t start = enabled ? game->elapsed * (SAMPLE_HZ / 1000) : 0;
    if (enabled && start >= songs[game->track].samples) start = 0;
    if (game->mode == INSO_PLAY || game->mode == INSO_PAUSE || game->mode == INSO_RESULT)
        p->length = 0;
    if (p->length && (p->pos >= p->length || !p->gain)) p->length = 0;
    if (!p->length && enabled && songs[game->track].samples) {
        p->track = game->track;
        p->first = start;
        p->length = songs[p->track].samples - start;
        if (p->length > PREVIEW_LENGTH) p->length = PREVIEW_LENGTH;
        p->pos = p->gain = 0;
    }
    if (!p->length) return;
    if (!enabled || game->track != p->track || start != p->first) {
        p->gain = p->gain > BLOCK ? p->gain - BLOCK : 0;
    } else {
        if (p->gain < FADE) p->gain += BLOCK;
        if (p->length - p->pos < p->gain) p->gain = p->length - p->pos;
    }
}

/* A combo increment is an accepted circle, slider head/part, or spinner.
 * Collapse multiple increases within one GUI frame to one audible attack. */
static inline int new_hit(const InsoGame *old, const InsoGame *next)
{
    return old->mode == INSO_PLAY && (next->mode == INSO_PLAY || next->mode == INSO_RESULT)
        && old->epoch == next->epoch && old->track == next->track && next->combo > old->combo;
}

static inline int16_t clamp_pcm(int32_t sample)
{
    return (int16_t)(sample > 32767 ? 32767 : sample < -32768 ? -32768 : sample);
}
