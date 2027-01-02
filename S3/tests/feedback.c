#include <assert.h>
#include <stdio.h>
#include "Audio.h"

int main(void)
{
    InsoGame before = {65535, INSO_PLAY, 1, 70000, 0x12345678, 900, 9980, 400, 0x39};
    uint8_t data[INSO_GAME_SIZE], out[INSO_SAMPLE_SIZE], frame[INSO_FRAME_SIZE];
    inso_encode_game(data, &before);
    InsoParser parser = {{0}, 0, 0};
    const uint8_t sizes[] = {2, 19, 2, 6, 20, 6, 19};
    for (unsigned i = 0; i < sizeof sizes; ++i) {
        uint8_t payload[INSO_SAMPLE_SIZE] = {0};
        memcpy(payload, data, sizeof data);
        unsigned len = inso_frame(frame, payload, sizes[i]);
        for (unsigned j = 0; j < len; ++j)
            assert(inso_parse(&parser, frame[j], 0, out) == (j+1 == len ? sizes[i] : 0));
        assert(!memcmp(out, payload, sizes[i]));
    }
    InsoGame next = inso_decode_game(out);
    assert(next.track == 1 && next.epoch == 65535 && next.elapsed == 70000);
    assert(next.points == 0x12345678 && next.accuracy == 9980 && next.combo == 900);
    assert(next.grades == 0x39 && !new_grades(&before, &next));
    ++next.total;
    assert(new_grades(&before, &next) == 1);
    next.total += 6;
    assert(new_grades(&before, &next) == 4);
    next.epoch = 0;
    assert(!new_grades(&before, &next));

    uint8_t header[HEADER_SIZE] = "INSOPCM1";
    inso_put32(header + 8, 24);
    inso_put32(header + 12, 2);
    assert(find_track(header, 0, 28).samples == 2);
    assert(!find_track(header, 0, 27).samples);
    assert(!find_track(header, 1, 28).samples);
    inso_put32(header + 12, 0xffffffff);
    assert(!find_track(header, 0, 28).samples);
    assert(!find_track(header, 2, 128).samples);
    header[7] = '2';
    inso_put32(header + 24, 100);
    inso_put32(header + 28, 14);
    assert(find_track(header, 2, 128).samples == 14);
    assert(!find_track(header, 2, 127).samples);
    assert(clamp_pcm(-37000) == -32768 && clamp_pcm(40000) == 32767);

    next = before;
    assert(!new_hit(&before, &next));
    ++next.combo;
    assert(new_hit(&before, &next));
    ++next.epoch;
    assert(!new_hit(&before, &next));
    next = before;
    next.combo = 0;
    assert(!new_hit(&before, &next));

    Track songs[2] = {{32, 3500000}, {7000032, 1400000}};
    Preview p = {0,0,0,0,0};
    next.mode = INSO_PREVIEW;
    next.track = 0;
    next.elapsed = 29159;
    for (int i = 0; i < FADE/BLOCK; ++i) preview_step(&p, &next, songs);
    assert(p.first == 29159*16 && p.gain == FADE && p.length == 20*SAMPLE_HZ);
    p.pos = p.length;
    preview_step(&p, &next, songs);
    assert(p.pos == 0 && p.first == 29159*16);
    next.track = 1;
    next.elapsed = 58962;
    for (int i = 0; i <= FADE/BLOCK; ++i) preview_step(&p, &next, songs);
    assert(p.track == 1 && p.first == 58962*16 && p.gain == FADE);
    next.mode = INSO_READY;
    for (int i = 0; i <= FADE/BLOCK; ++i) preview_step(&p, &next, songs);
    assert(!p.length);
    next.mode = INSO_PREVIEW;
    preview_step(&p, &next, songs);
    next.mode = INSO_PLAY;
    preview_step(&p, &next, songs);
    assert(!p.length);
    puts("PASS: mixed UART, score, deduplication, bounds, preview, hit and PCM clipping");
}
