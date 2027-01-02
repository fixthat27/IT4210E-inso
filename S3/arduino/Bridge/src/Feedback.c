#include "Feedback.h"
#include "Audio.h"
#include "driver/i2s_std.h"
#include "driver/ledc.h"
#include "esp_log.h"
#include "esp_partition.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

enum { DMA_BLOCKS = 3, LOST_MS = 750 };
static QueueHandle_t states, clocks;
static const esp_partition_t *audio;
static Track tracks[2], hit;
static i2s_chan_handle_t tx;
static bool led_ok;

static void led_init(void)
{
    ledc_timer_config_t timer = {
        .speed_mode = LEDC_LOW_SPEED_MODE, .duty_resolution = LEDC_TIMER_8_BIT,
        .timer_num = LEDC_TIMER_0, .freq_hz = 5000, .clk_cfg = LEDC_AUTO_CLK
    };
    if (ledc_timer_config(&timer) != ESP_OK) return;
    for (int i = 0; i < 3; ++i) {
        ledc_channel_config_t channel = {
            .gpio_num = 4 + i, .speed_mode = LEDC_LOW_SPEED_MODE,
            .channel = i, .timer_sel = LEDC_TIMER_0
        };
        if (ledc_channel_config(&channel) != ESP_OK) return;
    }
    led_ok = true;
}

static void led(int grade)
{
    static const uint8_t rgb[][3] = {
        {0,0,80}, {160,0,0}, {160,32,0}, {140,130,0}, {0,150,0}
    };
    static int previous = -2;
    if (!led_ok || grade == previous) return;
    previous = grade;
    for (int i = 0; i < 3; ++i) {
        ledc_set_duty(LEDC_LOW_SPEED_MODE, i, rgb[grade + 1][i]);
        ledc_update_duty(LEDC_LOW_SPEED_MODE, i);
    }
}

static bool start_audio(void)
{
    audio = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_ANY,
                                     "inso_audio");
    uint8_t header[HEADER_SIZE];
    if (audio && esp_partition_read(audio, 0, header, sizeof header) == ESP_OK) {
        for (int i = 0; i < 2; ++i) tracks[i] = find_track(header, i, audio->size);
        hit = find_track(header, 2, audio->size);
    }
    ESP_LOGI("inso", "Hit samples: %lu", (unsigned long)hit.samples);
    ESP_LOGI("inso", "PCM samples: %lu, %lu", (unsigned long)tracks[0].samples,
             (unsigned long)tracks[1].samples);

    i2s_chan_config_t channel = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);
    channel.dma_desc_num = DMA_BLOCKS;
    channel.dma_frame_num = BLOCK;
    channel.auto_clear = true;
    i2s_std_config_t config = {
        .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(SAMPLE_HZ),
        .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT,
                                                        I2S_SLOT_MODE_STEREO),
        .gpio_cfg = { .mclk = I2S_GPIO_UNUSED, .bclk = GPIO_NUM_12, .ws = GPIO_NUM_13,
                      .dout = GPIO_NUM_14, .din = I2S_GPIO_UNUSED }
    };
    return i2s_new_channel(&channel, &tx, NULL) == ESP_OK &&
           i2s_channel_init_std_mode(tx, &config) == ESP_OK && i2s_channel_enable(tx) == ESP_OK;
}

/* Adds up to a block, leaving any short tail silent. Gain uses thousandths. */
static bool mix_block(Track clip, uint32_t pos, unsigned gain, int32_t *mix)
{
    if (pos >= clip.samples) return false;
    unsigned count = clip.samples - pos;
    if (count > BLOCK) count = BLOCK;
    int16_t data[BLOCK];
    if (esp_partition_read(audio, clip.offset + 2 * pos, data, 2 * count) != ESP_OK) return false;
    for (unsigned i = 0; i < count; ++i) mix[i] += data[i] * (int)gain / 1000;
    return true;
}

static void playback(void *unused)
{
    bool sound = start_audio();
    if (!sound) ESP_LOGW("inso", "I2S unavailable");
    InsoGame game = {0}, next;
    Preview preview = {0};
    uint32_t voices[VOICES] = {0}; // remaining samples in each active hit
    unsigned voice_index = 0;
    uint32_t cursor = 0, seen = 0, flash = 0;
    unsigned blocks = 0;
    bool online = false;
    int grade = -1;
    for (;;) {
        uint32_t now = esp_timer_get_time() / 1000;
        if (online && now - seen >= LOST_MS) {
            memset(voices, 0, sizeof voices);
            preview.length = 0;
            online = false;
            game = (InsoGame){0};
        }
        if (xQueueReceive(states, &next, 0)) {
            if (next.mode == INSO_PLAY && (!online || game.epoch != next.epoch ||
                game.track != next.track || game.mode != INSO_PLAY)) {
                cursor = next.elapsed * (SAMPLE_HZ / 1000);
                blocks = 0;
                grade = -1;
                memset(voices, 0, sizeof voices);
            }
            if (next.mode != INSO_PLAY && next.mode != INSO_RESULT)
                memset(voices, 0, sizeof voices);
            if (new_grades(&game, &next)) {
                grade = next.grades & 3;
                flash = now;
            }
            if (new_hit(&game, &next)) voices[voice_index++ % VOICES] = hit.samples;
            online = true;
            seen = now;
            game = next;
        }
        if ((game.mode != INSO_PLAY && game.mode != INSO_RESULT) || now - flash >= 200)
            grade = -1;
        led(grade);
        display_state(&game, grade, online);
        if (!sound) {
            vTaskDelay(pdMS_TO_TICKS(5));
            continue;
        }
        Track *track = &tracks[game.track];
        bool playing = game.mode == INSO_PLAY && cursor < track->samples;
        int32_t mix[BLOCK] = {0};
        int16_t output[2 * BLOCK];
        if (playing && !mix_block(*track, cursor, 750, mix)) {
            track->samples = 0;
            playing = false;
        }
        preview_step(&preview, &game, tracks);
        if (preview.length) {
            Track part = tracks[preview.track];
            part.samples = preview.first + preview.length;
            if (!mix_block(part, preview.first + preview.pos, 400 * preview.gain / FADE, mix))
                tracks[preview.track].samples = 0;
            preview.pos += BLOCK;
        }
        for (unsigned i = 0; i < VOICES; ++i) {
            if (!voices[i]) continue;
            bool ok = mix_block(hit, hit.samples - voices[i], 800, mix);
            voices[i] = ok && voices[i] > BLOCK ? voices[i] - BLOCK : 0;
        }
        for (int i = 0; i < BLOCK; ++i)
            output[2*i] = output[2*i+1] = clamp_pcm(mix[i]);
        size_t written = 0;
        if (i2s_channel_write(tx, output, sizeof output, &written, 30) != ESP_OK ||
            written != sizeof output) {
            ESP_LOGW("inso", "I2S stalled, returning timing to STM32");
            sound = false;
        } else if (playing) {
            cursor += BLOCK;
            /* DMA-paced writes. Estimate the audible position behind the ring. */
            if (++blocks % 5 == 0) {
                uint8_t stamp[INSO_CLOCK_SIZE];
                inso_put16(stamp, game.epoch);
                inso_put32(stamp + 2, (cursor - DMA_BLOCKS * BLOCK) / (SAMPLE_HZ / 1000));
                xQueueOverwrite(clocks, stamp);
            }
        }
    }
}

void feedback_init(void)
{
    led_init();
    display_init();
    states = xQueueCreate(1, sizeof(InsoGame));
    clocks = xQueueCreate(1, INSO_CLOCK_SIZE);
    if (!states || !clocks || xTaskCreate(playback, "playback", 5120, NULL, 4, NULL) != pdPASS)
        ESP_LOGE("inso", "Feedback task unavailable");
}

void feedback_game(const uint8_t *payload)
{
    InsoGame game = inso_decode_game(payload);
    if (states && game.track < 2 && game.mode <= INSO_PREVIEW && game.accuracy <= 10000 &&
        game.elapsed <= 3600000) xQueueOverwrite(states, &game);
}

unsigned feedback_clock(uint8_t *frame)
{
    uint8_t stamp[INSO_CLOCK_SIZE];
    if (!clocks || !xQueueReceive(clocks, stamp, 0)) return 0;
    return inso_frame(frame, stamp, sizeof stamp);
}
