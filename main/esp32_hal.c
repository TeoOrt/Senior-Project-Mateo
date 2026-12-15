#include "esp32_hal.h"

#include <stddef.h>

#include "board_pins.h"
#include "driver/gpio.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_log.h"

static const char *TAG = "ev2g_hal";

typedef struct {
    adc_oneshot_unit_handle_t adc_handle;
} esp32_hal_ctx_t;

static esp32_hal_ctx_t s_hal_ctx = {0};

static gpio_num_t relay_to_gpio(ev2g_relay_id_t relay)
{
    switch (relay) {
        case EV2G_RELAY_GRID_CHARGE:
            return EV2G_PIN_RELAY_GRID;
        case EV2G_RELAY_HOUSE_1:
            return EV2G_PIN_RELAY_HOUSE_1;
        case EV2G_RELAY_HOUSE_2:
            return EV2G_PIN_RELAY_HOUSE_2;
        default:
            return GPIO_NUM_NC;
    }
}

static bool adc_to_esp_channel(ev2g_adc_channel_t ch, adc_channel_t *out)
{
    switch (ch) {
        case EV2G_ADC_BATTERY:
            *out = EV2G_ADC_CH_BATTERY;
            return true;
        case EV2G_ADC_HOUSE_1:
            *out = EV2G_ADC_CH_HOUSE_1;
            return true;
        case EV2G_ADC_HOUSE_2:
            *out = EV2G_ADC_CH_HOUSE_2;
            return true;
        case EV2G_ADC_AUX:
            *out = EV2G_ADC_CH_AUX;
            return true;
        default:
            return false;
    }
}

static ev2g_status_t hal_set_relay_pin(void *ctx, ev2g_relay_id_t relay, bool active)
{
    (void)ctx;
    gpio_num_t pin = relay_to_gpio(relay);
    if (pin == GPIO_NUM_NC) {
        return EV2G_ERR_INVALID_ARG;
    }
    esp_err_t err = gpio_set_level(pin, active ? 1 : 0);
    return (err == ESP_OK) ? EV2G_OK : EV2G_ERR_HAL;
}

static ev2g_status_t hal_set_status_led(void *ctx, bool on)
{
    (void)ctx;
    esp_err_t err = gpio_set_level(EV2G_PIN_STATUS_LED, on ? 1 : 0);
    return (err == ESP_OK) ? EV2G_OK : EV2G_ERR_HAL;
}

static ev2g_status_t hal_read_adc_raw(void *ctx, ev2g_adc_channel_t channel, uint16_t *out_raw)
{
    esp32_hal_ctx_t *hctx = (esp32_hal_ctx_t *)ctx;
    adc_channel_t esp_ch;
    if (hctx == NULL || hctx->adc_handle == NULL || out_raw == NULL ||
        !adc_to_esp_channel(channel, &esp_ch)) {
        return EV2G_ERR_INVALID_ARG;
    }

    int raw = 0;
    esp_err_t err = adc_oneshot_read(hctx->adc_handle, esp_ch, &raw);
    if (err != ESP_OK || raw < 0) {
        return EV2G_ERR_HAL;
    }

    *out_raw = (raw > 4095) ? 4095U : (uint16_t)raw;
    return EV2G_OK;
}

static void hal_log_info(void *ctx, const char *message)
{
    (void)ctx;
    if (message != NULL) {
        ESP_LOGI(TAG, "%s", message);
    }
}

esp_err_t esp32_hal_init(ev2g_hal_t *out_hal)
{
    if (out_hal == NULL) {
        return ESP_ERR_INVALID_ARG;
    }

    const uint64_t out_mask = (1ULL << EV2G_PIN_STATUS_LED) |
                              (1ULL << EV2G_PIN_RELAY_GRID) |
                              (1ULL << EV2G_PIN_RELAY_HOUSE_1) |
                              (1ULL << EV2G_PIN_RELAY_HOUSE_2);

    gpio_config_t io_conf = {
        .pin_bit_mask = out_mask,
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    esp_err_t err = gpio_config(&io_conf);
    if (err != ESP_OK) {
        return err;
    }

    /* Drive all pins to a known safe LOW state before enabling Wi-Fi/HTTP */
    gpio_set_level(EV2G_PIN_STATUS_LED, 0);
    gpio_set_level(EV2G_PIN_RELAY_GRID, 0);
    gpio_set_level(EV2G_PIN_RELAY_HOUSE_1, 0);
    gpio_set_level(EV2G_PIN_RELAY_HOUSE_2, 0);

    adc_oneshot_unit_init_cfg_t unit_cfg = {
        .unit_id = ADC_UNIT_1,
        .ulp_mode = ADC_ULP_MODE_DISABLE,
    };
    err = adc_oneshot_new_unit(&unit_cfg, &s_hal_ctx.adc_handle);
    if (err != ESP_OK) {
        return err;
    }

    adc_oneshot_chan_cfg_t chan_cfg = {
        .bitwidth = ADC_BITWIDTH_12,
        .atten = ADC_ATTEN_DB_12,
    };
    const adc_channel_t channels[] = {
        EV2G_ADC_CH_BATTERY,
        EV2G_ADC_CH_HOUSE_1,
        EV2G_ADC_CH_HOUSE_2,
        EV2G_ADC_CH_AUX,
    };
    for (size_t i = 0; i < (sizeof(channels) / sizeof(channels[0])); ++i) {
        err = adc_oneshot_config_channel(s_hal_ctx.adc_handle, channels[i], &chan_cfg);
        if (err != ESP_OK) {
            return err;
        }
    }

    out_hal->ctx = &s_hal_ctx;
    out_hal->set_relay_pin = hal_set_relay_pin;
    out_hal->set_status_led = hal_set_status_led;
    out_hal->read_adc_raw = hal_read_adc_raw;
    out_hal->log_info = hal_log_info;
    return ESP_OK;
}
