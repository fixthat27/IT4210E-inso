#include "Feedback.h"
#include <stdio.h>
#include "driver/i2c_master.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

typedef struct { InsoGame game; int grade, online; } View;
static QueueHandle_t views;
static i2c_master_dev_handle_t oled;

/* Five columns per glyph, top pixel in bit zero. */
static const char alphabet[] = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ.%";
static const uint8_t font[][5] = {
    {62,81,73,69,62},{0,66,127,64,0},{98,81,73,73,70},{34,65,73,73,54},
    {24,20,18,127,16},{39,69,69,69,57},{62,73,73,73,48},{1,113,9,5,3},
    {54,73,73,73,54},{6,73,73,73,62},
    {126,9,9,9,126},{127,73,73,73,54},{62,65,65,65,34},{127,65,65,34,28},
    {127,73,73,73,65},{127,9,9,9,1},{62,65,73,73,122},{127,8,8,8,127},
    {0,65,127,65,0},{32,64,65,63,1},{127,8,20,34,65},{127,64,64,64,64},
    {127,2,12,2,127},{127,4,8,16,127},{62,65,65,65,62},{127,9,9,9,6},
    {62,65,81,33,94},{127,9,25,41,70},{38,73,73,73,50},{1,1,127,1,1},
    {63,64,64,64,63},{31,32,64,32,31},{63,64,56,64,63},{99,20,8,20,99},
    {3,4,120,4,3},{97,81,73,69,67},{0,96,96,0,0},{67,35,8,100,98}
};

static bool send(const uint8_t *data, size_t count)
{
    return i2c_master_transmit(oled, data, count, 30) == ESP_OK;
}

static bool line(unsigned row, const char *s)
{
    uint8_t pages[2][129] = {{0x40},{0x40}};
    for (unsigned i = 0; i < 10 && s[i]; ++i) {
        const char *glyph = strchr(alphabet, s[i]);
        if (!glyph) continue;
        for (unsigned x = 0; x < 5; ++x) {
            unsigned column = font[glyph - alphabet][x];
            for (unsigned y = 0; y < 7; ++y) {
                if (!(column & (1 << y))) continue;
                unsigned pos = 5 + i * 12 + x * 2;
                uint8_t bits = 3 << (2 * (y % 4));
                pages[y/4][pos] |= bits;
                pages[y/4][pos+1] |= bits;
            }
        }
    }
    for (unsigned i = 0; i < 2; ++i) {
        uint8_t cmd[] = {0, (uint8_t)(0xb0 + row * 2 + i), 0, 0x10};
        if (!send(cmd, sizeof cmd) || !send(pages[i], sizeof pages[i])) return false;
    }
    return true;
}

static void display_task(void *unused)
{
    i2c_master_bus_handle_t bus;
    i2c_master_bus_config_t cfg = {
        .i2c_port = I2C_NUM_0, .sda_io_num = GPIO_NUM_8, .scl_io_num = GPIO_NUM_9,
        .clk_source = I2C_CLK_SRC_DEFAULT, .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true
    };
    if (i2c_new_master_bus(&cfg, &bus) != ESP_OK) {
        vTaskDelete(NULL);
        return;
    }
    const uint8_t init[] = {0,0xae,0xd5,0x80,0xa8,63,0xd3,0,0x40,0x8d,0x14,
                            0x20,2,0xa1,0xc8,0xda,0x12,0x81,0x7f,0xd9,0xf1,
                            0xdb,0x40,0xa4,0xa6,0xaf};
    const char *modes[] = {"READY","PLAY","PAUSED","RESULT","PREVIEW"};
    const char *grades[] = {"MISS","MEH 50","GOOD 100","PERFECT"};
    for (;;) {
        unsigned addr = 0x3c;
        while (addr <= 0x3d && i2c_master_probe(bus, addr, 30) != ESP_OK) ++addr;
        i2c_device_config_t device = { .dev_addr_length = I2C_ADDR_BIT_LEN_7,
                                       .device_address = addr, .scl_speed_hz = 400000 };
        if (addr <= 0x3d && i2c_master_bus_add_device(bus, &device, &oled) == ESP_OK) {
            char last[4][20] = {{0}};
            bool ok = send(init, sizeof init);
            while (ok) {
                View v;
                xQueueReceive(views, &v, portMAX_DELAY);
                char rows[4][20];
                snprintf(rows[0], 20, "%s", !v.online ? "WAIT STM32" :
                    v.grade >= 0 ? grades[v.grade] : modes[v.game.mode]);
                snprintf(rows[1], 20, "%010lu", (unsigned long)v.game.points);
                snprintf(rows[2], 20, "COMBO%5u", v.game.combo);
                snprintf(rows[3], 20, "ACC%3u.%02u%%", v.game.accuracy/100, v.game.accuracy%100);
                for (int i = 0; ok && i < 4; ++i) {
                    if (strcmp(last[i], rows[i])) {
                        ok = line(i, rows[i]);
                        strcpy(last[i], rows[i]);
                    }
                }
                vTaskDelay(pdMS_TO_TICKS(100));
            }
            i2c_master_bus_rm_device(oled);
        }
        vTaskDelay(pdMS_TO_TICKS(2000));
    }
}

void display_init(void)
{
    views = xQueueCreate(1, sizeof(View));
    if (views) xTaskCreate(display_task, "oled", 4096, NULL, 1, NULL);
}

void display_state(const InsoGame *game, int grade, int online)
{
    View v = {*game, grade, online};
    if (views) xQueueOverwrite(views, &v);
}
