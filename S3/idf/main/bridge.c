/* ESP32-S3 central. BLE callbacks do discovery or copy one sample into a
 * bounded queue. Only app_main touches UART1, so the radio never waits for TX. */
#include "driver/uart.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "nvs_flash.h"
#include "nimble/nimble_port.h"
#include "nimble/nimble_port_freertos.h"
#include "host/ble_hs.h"
#include "host/util/util.h"
#include "InsoLink.h"
#include "Feedback.h"

static const char *TAG = "bridge";
static const ble_uuid128_t service = BLE_UUID128_INIT(INSO_UUID_BYTES(1));
static const ble_uuid128_t motion = BLE_UUID128_INIT(INSO_UUID_BYTES(2));
static QueueHandle_t samples;
static uint8_t own;
static uint16_t first, last, value_handle, cccd;
static int gap_event(struct ble_gap_event *event, void *arg);

static void scan(void)
{
    struct ble_gap_disc_params params = {.passive = 1, .filter_duplicates = 1};
    ESP_LOGI(TAG, "Scanning for Inso");
    ESP_ERROR_CHECK(ble_gap_disc(own, BLE_HS_FOREVER, &params, gap_event, NULL));
}

static void on_sync(void)
{
    ESP_ERROR_CHECK(ble_hs_util_ensure_addr(0));
    ESP_ERROR_CHECK(ble_hs_id_infer_auto(0, &own));
    scan();
}

/* A failed procedure must not leave a connected but silent client. The
 * disconnect event starts the next scan. No GATT handles survive reconnect. */
static void check_step(uint16_t conn, int rc)
{
    if (rc) {
        ESP_LOGW(TAG, "GATT step failed (%d), reconnecting", rc);
        ble_gap_terminate(conn, BLE_ERR_REM_USER_CONN_TERM);
    }
}

static int subscribed(uint16_t conn, const struct ble_gatt_error *err,
                      struct ble_gatt_attr *attr, void *arg)
{
    check_step(conn, err->status);
    if (!err->status) ESP_LOGI(TAG, "Subscribed to motion");
    return 0;
}

/* Discover the real Client Characteristic Configuration Descriptor. Its
 * handle can differ between Arduino and IDF. This service has just one value. */
static int descriptor_found(uint16_t conn, const struct ble_gatt_error *err,
                            uint16_t chr, const struct ble_gatt_dsc *dsc, void *arg)
{
    if (!err->status) {
        if (ble_uuid_u16(&dsc->uuid.u) == 0x2902) cccd = dsc->handle;
    } else if (err->status == BLE_HS_EDONE && cccd) {
        const uint8_t notify[] = {1, 0};
        check_step(conn, ble_gattc_write_flat(conn, cccd, notify, sizeof notify, subscribed, NULL));
    } else check_step(conn, err->status);
    return 0;
}

static int characteristic_found(uint16_t conn, const struct ble_gatt_error *err,
                                const struct ble_gatt_chr *chr, void *arg)
{
    if (!err->status) {
        if (chr->properties & BLE_GATT_CHR_PROP_NOTIFY) value_handle = chr->val_handle;
    } else if (err->status == BLE_HS_EDONE && value_handle) {
        check_step(conn, ble_gattc_disc_all_dscs(conn, value_handle, last, descriptor_found, NULL));
    } else check_step(conn, err->status);
    return 0;
}

static int service_found(uint16_t conn, const struct ble_gatt_error *err,
                         const struct ble_gatt_svc *svc, void *arg)
{
    if (!err->status) {
        first = svc->start_handle;
        last = svc->end_handle;
    } else if (err->status == BLE_HS_EDONE && first) {
        check_step(conn, ble_gattc_disc_chrs_by_uuid(conn, first, last, &motion.u,
                                                   characteristic_found, NULL));
    } else check_step(conn, err->status);
    return 0;
}

static void consider(const struct ble_gap_disc_desc *report)
{
    struct ble_hs_adv_fields fields;
    if (ble_hs_adv_parse_fields(&fields, report->data, report->length_data)) return;
    for (int i = 0; i < fields.num_uuids128; ++i) {
        if (ble_uuid_cmp(&fields.uuids128[i].u, &service.u)) continue;
        if (ble_gap_disc_cancel()) return;
        if (ble_gap_connect(own, &report->addr, 5000, NULL, gap_event, NULL)) scan();
        return;
    }
}

static int gap_event(struct ble_gap_event *event, void *arg)
{
    switch (event->type) {
    case BLE_GAP_EVENT_DISC:
        consider(&event->disc);
        break;
    case BLE_GAP_EVENT_CONNECT: {
        if (event->connect.status) {
            scan();
            break;
        }
        uint16_t conn = event->connect.conn_handle;
        first = last = value_handle = cccd = 0;
        check_step(conn, ble_gattc_disc_svc_by_uuid(conn, &service.u, service_found, NULL));
        break;
    }
    case BLE_GAP_EVENT_NOTIFY_RX: {
        uint8_t packet[INSO_SAMPLE_SIZE];
        struct os_mbuf *om = event->notify_rx.om;
        if (event->notify_rx.attr_handle == value_handle &&
            OS_MBUF_PKTLEN(om) == sizeof packet &&
            os_mbuf_copydata(om, 0, sizeof packet, packet) == 0) {
            /* Queue copies the bytes before NimBLE releases the mbuf. */
            if (xQueueSend(samples, packet, 0) != pdTRUE) ESP_LOGW(TAG, "Queue full");
        }
        break;
    }
    case BLE_GAP_EVENT_DISCONNECT:
        xQueueReset(samples);
        scan();
        break;
    }
    return 0;
}

static void host_task(void *arg)
{
    nimble_port_run();
    nimble_port_freertos_deinit();
}

void app_main(void)
{
    ESP_ERROR_CHECK(nvs_flash_init());
    const uart_config_t config = {
        .baud_rate = INSO_BAUD, .data_bits = UART_DATA_8_BITS,
        .parity = UART_PARITY_DISABLE, .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE, .source_clk = UART_SCLK_DEFAULT
    };
    ESP_ERROR_CHECK(uart_driver_install(UART_NUM_1, 512, 512, 0, NULL, 0));
    ESP_ERROR_CHECK(uart_param_config(UART_NUM_1, &config));
    ESP_ERROR_CHECK(uart_set_pin(UART_NUM_1, INSO_TX, INSO_RX, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE));
    samples = xQueueCreate(16, INSO_SAMPLE_SIZE);
    ESP_ERROR_CHECK(samples ? ESP_OK : ESP_ERR_NO_MEM);
    ESP_ERROR_CHECK(nimble_port_init());
    ble_hs_cfg.sync_cb = on_sync;
    nimble_port_freertos_init(host_task);

    feedback_init();
    InsoParser rx = {0};
    InsoSample last_sample = {0};
    unsigned sent = 0, replies = 0, last_ack = 0;
    int64_t report = esp_timer_get_time();
    for (;;) {
        uint8_t packet[INSO_SAMPLE_SIZE], frame[INSO_FRAME_SIZE];
        if (xQueueReceive(samples, packet, pdMS_TO_TICKS(2))) {
            last_sample = inso_decode(packet);
            unsigned n = inso_frame(frame, packet, sizeof packet);
            if (uart_write_bytes(UART_NUM_1, frame, n) == (int)n) ++sent;
            else ESP_LOGW(TAG, "Short UART write");
        }
        /* ACKs are diagnostic only. An unplugged PC12 must not stall output. */
        uint8_t buf[64];
        int count = uart_read_bytes(UART_NUM_1, buf, sizeof buf, 0);
        for (int i = 0; i < count; ++i) {
            int n = inso_parse(&rx, buf[i], 0, packet);
            if (n == INSO_ACK_SIZE) {
                last_ack = inso_u16(packet);
                ++replies;
            } else if (n == INSO_GAME_SIZE) feedback_game(packet);
        }
        unsigned length = feedback_clock(frame);
        if (length) uart_write_bytes(UART_NUM_1, frame, length);
        int64_t now = esp_timer_get_time();
        if (now - report >= 1000000) {
            ESP_LOGI(TAG, "sent=%u ack=%u last_ack=%u", sent, replies, last_ack);
            if (sent)
                ESP_LOGI(TAG, "seq=%u a=%d,%d,%d g=%d,%d,%d held=%u", last_sample.sequence,
                         last_sample.accel[0], last_sample.accel[1], last_sample.accel[2],
                         last_sample.gyro[0], last_sample.gyro[1], last_sample.gyro[2], last_sample.held);
            sent = replies = 0;
            report = now;
        }
    }
}
