/* ESP32 handheld. The CH340 connects the USB port to UART0 for flashing/logs. */
#include <stdatomic.h>
#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs_flash.h"
#include "nimble/nimble_port.h"
#include "nimble/nimble_port_freertos.h"
#include "host/ble_hs.h"
#include "host/util/util.h"
#include "services/gap/ble_svc_gap.h"
#include "services/gatt/ble_svc_gatt.h"
#include "InsoMotion.h"

static const char *TAG = "controller";
static i2c_master_bus_handle_t bus;
static i2c_master_dev_handle_t imu;
static const ble_uuid128_t service = BLE_UUID128_INIT(INSO_UUID_BYTES(1));
static const ble_uuid128_t motion = BLE_UUID128_INIT(INSO_UUID_BYTES(2));
static uint16_t value_handle;
/* The NimBLE task owns subscription changes. app_main only takes a snapshot. */
static atomic_uint subscriber = BLE_HS_CONN_HANDLE_NONE;

static bool write_reg(uint8_t reg, uint8_t value)
{
    const uint8_t cmd[] = {reg, value};
    return i2c_master_transmit(imu, cmd, sizeof cmd, 30) == ESP_OK;
}

static bool read_reg(uint8_t reg, uint8_t *data, size_t count)
{
    return i2c_master_transmit_receive(imu, &reg, 1, data, count, 30) == ESP_OK;
}

static bool configure_imu(void)
{
    if (imu) {
        ESP_ERROR_CHECK(i2c_master_bus_rm_device(imu));
        imu = NULL;
    }
    for (unsigned addr = 0x68; addr <= 0x69; ++addr) {
        if (i2c_master_probe(bus, addr, 30) != ESP_OK) continue;
        i2c_device_config_t dev = {
            .dev_addr_length = I2C_ADDR_BIT_LEN_7,
            .device_address = addr, .scl_speed_hz = INSO_I2C_HZ
        };
        ESP_ERROR_CHECK(i2c_master_bus_add_device(bus, &dev, &imu));
        uint8_t id;
        if (read_reg(MPU_WHO_AM_I, &id, 1) && id == MPU_ID) {
            if (!write_reg(MPU_POWER, 1)) return false;
            vTaskDelay(pdMS_TO_TICKS(100));
            for (unsigned i = 0; i < sizeof inso_settings / sizeof inso_settings[0]; ++i)
                if (!write_reg(inso_settings[i][0], inso_settings[i][1])) return false;
            ESP_LOGI(TAG, "MPU-6500 at 0x%02x", addr);
            return true;
        }
        ESP_ERROR_CHECK(i2c_master_bus_rm_device(imu));
        imu = NULL;
    }
    return false;
}

/* Notification-only value. The stack handles the CCCD and sends SUBSCRIBE. */
static int access_value(uint16_t conn, uint16_t attr,
                        struct ble_gatt_access_ctxt *ctx, void *arg)
{
    return BLE_ATT_ERR_READ_NOT_PERMITTED;
}

static const struct ble_gatt_svc_def services[] = {
    {.type = BLE_GATT_SVC_TYPE_PRIMARY, .uuid = &service.u,
     .characteristics = (struct ble_gatt_chr_def[]) {
        {.uuid = &motion.u, .access_cb = access_value,
         .flags = BLE_GATT_CHR_F_NOTIFY, .val_handle = &value_handle},
        {0}
     }},
    {0}
};

static void advertise(void);

static int gap_event(struct ble_gap_event *event, void *arg)
{
    switch (event->type) {
    case BLE_GAP_EVENT_CONNECT:
        if (event->connect.status) advertise();
        break;
    case BLE_GAP_EVENT_SUBSCRIBE:
        if (event->subscribe.attr_handle == value_handle) {
            subscriber = event->subscribe.cur_notify ?
                         event->subscribe.conn_handle : BLE_HS_CONN_HANDLE_NONE;
            ESP_LOGI(TAG, "notifications %s", event->subscribe.cur_notify ? "on" : "off");
        }
        break;
    case BLE_GAP_EVENT_DISCONNECT:
    case BLE_GAP_EVENT_ADV_COMPLETE:
        subscriber = BLE_HS_CONN_HANDLE_NONE;
        advertise();
        break;
    }
    return 0;
}

static void advertise(void)
{
    uint8_t own;
    struct ble_hs_adv_fields fields = {
        .flags = BLE_HS_ADV_F_DISC_GEN | BLE_HS_ADV_F_BREDR_UNSUP,
        .uuids128 = &service, .num_uuids128 = 1, .uuids128_is_complete = 1,
        .name = (const uint8_t *)"Inso", .name_len = 4, .name_is_complete = 1
    };
    struct ble_gap_adv_params params = {
        .conn_mode = BLE_GAP_CONN_MODE_UND, .disc_mode = BLE_GAP_DISC_MODE_GEN
    };
    subscriber = BLE_HS_CONN_HANDLE_NONE;
    ESP_ERROR_CHECK(ble_hs_util_ensure_addr(0));
    ESP_ERROR_CHECK(ble_hs_id_infer_auto(0, &own));
    ESP_ERROR_CHECK(ble_gap_adv_set_fields(&fields));
    ESP_ERROR_CHECK(ble_gap_adv_start(own, NULL, BLE_HS_FOREVER, &params, gap_event, NULL));
}

static void host_task(void *arg)
{
    nimble_port_run();
    nimble_port_freertos_deinit();
}

void app_main(void)
{
    ESP_ERROR_CHECK(nvs_flash_init());
    i2c_master_bus_config_t cfg = {
        .i2c_port = I2C_NUM_0, .sda_io_num = INSO_SDA, .scl_io_num = INSO_SCL,
        .clk_source = I2C_CLK_SRC_DEFAULT, .glitch_ignore_cnt = 7
    };
    ESP_ERROR_CHECK(i2c_new_master_bus(&cfg, &bus));
    gpio_config_t keys = {
        .pin_bit_mask = (1ULL << INSO_CLICK_PIN) | (1ULL << INSO_RECENTER_PIN),
        .mode = GPIO_MODE_INPUT, .pull_up_en = GPIO_PULLUP_ENABLE
    };
    ESP_ERROR_CHECK(gpio_config(&keys));

    ESP_ERROR_CHECK(nimble_port_init());
    ble_hs_cfg.sync_cb = advertise;
    ble_svc_gap_init();
    ble_svc_gatt_init();
    ESP_ERROR_CHECK(ble_gatts_count_cfg(services));
    ESP_ERROR_CHECK(ble_gatts_add_svcs(services));
    nimble_port_freertos_init(host_task);

    InsoController controller = {0};
    unsigned drops = 0;
    for (;;) {
        if (!configure_imu()) {
            ESP_LOGW(TAG, "Check SDA/SCL, power and WHO_AM_I (expected 0x70)");
            vTaskDelay(pdMS_TO_TICKS(1000));
            continue;
        }
        TickType_t wake = xTaskGetTickCount();
        for (;;) {
            vTaskDelayUntil(&wake, pdMS_TO_TICKS(INSO_PERIOD_MS));
            uint8_t burst[INSO_BURST_SIZE], packet[INSO_SAMPLE_SIZE];
            if (!read_reg(MPU_DATA, burst, sizeof burst)) break; /* Re-probe, never reuse stale axes. */
            uint32_t now = (uint32_t)(esp_timer_get_time() / 1000);
            uint8_t down = inso_buttons(gpio_get_level(INSO_CLICK_PIN), gpio_get_level(INSO_RECENTER_PIN));
            inso_pack(&controller, now, down, burst, packet);
            uint16_t conn = subscriber;
            if (conn != BLE_HS_CONN_HANDLE_NONE) {
                /* notify_custom consumes the mbuf even on a failed send. */
                struct os_mbuf *om = ble_hs_mbuf_from_flat(packet, sizeof packet);
                if (!om || ble_gatts_notify_custom(conn, value_handle, om)) ++drops;
            }
            if (controller.sequence % 100 == 0)
                ESP_LOGI(TAG, "seq=%u az=%d held=%u drops=%u", inso_u16(packet),
                         inso_axis(packet + 10), controller.held, drops);
        }
    }
}
