#include "app.h"
#include "app_button_policy.h"

#include "driver/gpio.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_attr.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "sdkconfig.h"
#include <stdint.h>
#include <stdlib.h>

#define BUTTON_DEBOUNCE_MS     30
#define BUTTON_DEBOUNCE_US     (BUTTON_DEBOUNCE_MS * 1000LL)
#define POT_SAMPLE_PERIOD_MS   250
#define LDR_SAMPLE_PERIOD_MS   500
#define ADC_SAMPLE_COUNT       8
#define BUTTON_EVENT_QUEUE_LEN 8

static const char *TAG = "input";
static adc_oneshot_unit_handle_t adc;
static QueueHandle_t button_events;

typedef struct {
    int pin;
    int stable_level;
    int64_t debounce_due_us;
    int64_t down_us;
    int64_t gesture_due_us;
    sl_event_type_t event;
    sl_button_policy_t gesture;
} button_t;

static void IRAM_ATTR gpio_isr_handler(void *arg)
{
    uint32_t pin = (uint32_t)(uintptr_t)arg;
    BaseType_t task_woken = pdFALSE;
    if (button_events != NULL)
        xQueueSendFromISR(button_events, &pin, &task_woken);
    if (task_woken == pdTRUE)
        portYIELD_FROM_ISR();
}

static button_t *button_from_pin(button_t *power, button_t *mode, uint32_t pin)
{
    if (pin == (uint32_t)power->pin)
        return power;
    if (pin == (uint32_t)mode->pin)
        return mode;
    return NULL;
}

static void post_button_gesture(const button_t *button, sl_button_gesture_t gesture)
{
    sl_event_t event;
    if (!sl_button_gesture_to_event(gesture, &event))
        return;

    if (gesture == SL_BUTTON_TOGGLE_MODE)
        ESP_LOGI(TAG, "GPIO%d short press: switching Manual/Auto mode", button->pin);
    else
        ESP_LOGI(TAG, "GPIO%d single press: toggling light power", button->pin);

    if (app_post(event) != ESP_OK)
        ESP_LOGW(TAG, "Button queue full");
}

static void handle_debounced_button(button_t *button, int64_t now_us)
{
    if (button->debounce_due_us == 0 || now_us < button->debounce_due_us)
        return;

    button->debounce_due_us = 0;
    int level = gpio_get_level(button->pin);
    if (level == button->stable_level)
        return;
    button->stable_level = level;

    if (button->event == SL_TOGGLE_MODE) {
        if (level == 0) {
            button->down_us = now_us;
            return;
        }
        if (button->down_us == 0)
            return;

        int64_t held_us = now_us - button->down_us;
        button->down_us = 0;
        if (held_us >= 10000000) {
            sl_button_policy_cancel(&button->gesture);
            button->gesture_due_us = 0;
            ESP_LOGI(TAG, "GPIO%d held for reset to factory", button->pin);
            app_cloud_reset(true);
        } else if (held_us >= 5000000) {
            sl_button_policy_cancel(&button->gesture);
            button->gesture_due_us = 0;
            ESP_LOGI(TAG, "GPIO%d held for Wi-Fi reset", button->pin);
            app_cloud_reset(false);
        } else {
            sl_button_gesture_t gesture =
                sl_button_policy_release(&button->gesture, (uint32_t)(now_us / 1000LL));
            button->gesture_due_us = button->gesture.pending ?
                now_us + (int64_t)SL_BUTTON_DOUBLE_CLICK_WINDOW_MS * 1000LL : 0;
            post_button_gesture(button, gesture);
        }
    } else if (level == 0 && app_post((sl_event_t){.type = button->event}) != ESP_OK) {
        ESP_LOGW(TAG, "Power queue full");
    }
}

static void handle_mode_gesture_expiry(button_t *button, int64_t now_us)
{
    if (button->event != SL_TOGGLE_MODE || button->gesture_due_us == 0 ||
        now_us < button->gesture_due_us || gpio_get_level(button->pin) == 0)
        return;

    button->gesture_due_us = 0;
    post_button_gesture(button, sl_button_policy_expire(&button->gesture,
                                                         (uint32_t)(now_us / 1000LL)));
}

static bool read_adc_average(int channel, int *average)
{
    int total = 0;
    for (int i = 0; i < ADC_SAMPLE_COUNT; i++) {
        int raw = 0;
        if (adc_oneshot_read(adc, channel, &raw) != ESP_OK)
            return false;
        total += raw;
    }
    *average = total / ADC_SAMPLE_COUNT;
    return true;
}

static void sample_potentiometer(float *pot)
{
    int raw = 0;
    if (!read_adc_average(CONFIG_SL_POT_ADC, &raw)) {
        ESP_LOGW(TAG, "Potentiometer ADC read failed");
        return;
    }

    /* Eight ADC samples suppress noise; this keeps Manual response prompt at 250 ms. */
    *pot = *pot < 0 ? raw : *pot * 0.2f + raw * 0.8f;
    if (app_post((sl_event_t){.type = SL_POT, .value = (int)(*pot * 100 / 4095 + 0.5f)}) != ESP_OK)
        ESP_LOGW(TAG, "Potentiometer queue full");
}

static void sample_ldr(float *ldr)
{
    int raw = 0;
    if (!read_adc_average(CONFIG_SL_LDR_ADC, &raw)) {
        if (app_post((sl_event_t){.type = SL_SENSOR, .value = -1, .extra = CONFIG_SL_AUTO_FALLBACK}) != ESP_OK)
            ESP_LOGW(TAG, "LDR fallback queue full");
        return;
    }

    *ldr = *ldr < 0 ? raw : *ldr * 0.6f + raw * 0.4f;
    int ambient = (int)((*ldr - CONFIG_SL_LDR_DARK_RAW) * 100 /
                        (CONFIG_SL_LDR_BRIGHT_RAW - CONFIG_SL_LDR_DARK_RAW));
    if (app_post((sl_event_t){.type = SL_SENSOR, .value = (int)*ldr, .extra = ambient}) != ESP_OK)
        ESP_LOGW(TAG, "LDR queue full");
}

static TickType_t ticks_until(int64_t deadline_us, int64_t now_us)
{
    if (deadline_us <= now_us)
        return 0;

    uint64_t wait_ms = (uint64_t)(deadline_us - now_us + 999) / 1000U;
    TickType_t ticks = pdMS_TO_TICKS(wait_ms);
    return ticks == 0 ? 1 : ticks;
}

static int64_t next_deadline(const button_t *power, const button_t *mode, int64_t sample_due_us)
{
    int64_t deadline = sample_due_us;
    if (power->debounce_due_us && power->debounce_due_us < deadline)
        deadline = power->debounce_due_us;
    if (mode->debounce_due_us && mode->debounce_due_us < deadline)
        deadline = mode->debounce_due_us;
    if (mode->gesture_due_us && gpio_get_level(mode->pin) != 0 &&
        mode->gesture_due_us < deadline)
        deadline = mode->gesture_due_us;
    return deadline;
}

static void input_task(void *arg)
{
    (void)arg;
    button_t power = {.pin = CONFIG_SL_POWER_GPIO, .event = SL_TOGGLE_POWER};
    button_t mode = {.pin = CONFIG_SL_MODE_GPIO, .event = SL_TOGGLE_MODE};
    power.stable_level = gpio_get_level(power.pin);
    mode.stable_level = gpio_get_level(mode.pin);
    sl_button_policy_init(&mode.gesture);

    float pot = -1;
    float ldr = -1;
    sl_mode_t previous_mode = -1;
    int64_t next_sample_us = esp_timer_get_time();

    while (true) {
        app_snapshot_t snapshot;
        app_snapshot(&snapshot);
        sl_mode_t mode_value = snapshot.model.settings.mode;
        int64_t now_us = esp_timer_get_time();

        if (mode_value != previous_mode) {
            previous_mode = mode_value;
            next_sample_us = now_us;
        }

        int64_t deadline_us = next_deadline(&power, &mode, next_sample_us);
        uint32_t pin = 0;
        if (xQueueReceive(button_events, &pin, ticks_until(deadline_us, now_us)) == pdPASS) {
            button_t *button = button_from_pin(&power, &mode, pin);
            if (button != NULL)
                button->debounce_due_us = esp_timer_get_time() + BUTTON_DEBOUNCE_US;
            continue;
        }

        now_us = esp_timer_get_time();
        handle_debounced_button(&power, now_us);
        handle_debounced_button(&mode, now_us);
        handle_mode_gesture_expiry(&mode, now_us);

        if (now_us < next_sample_us)
            continue;

        if (mode_value == SL_MANUAL) {
            sample_potentiometer(&pot);
            next_sample_us = now_us + POT_SAMPLE_PERIOD_MS * 1000LL;
        } else if (mode_value == SL_AUTO) {
            sample_ldr(&ldr);
            next_sample_us = now_us + LDR_SAMPLE_PERIOD_MS * 1000LL;
        }
    }
}

esp_err_t app_input_init(void)
{
    if (CONFIG_SL_LDR_BRIGHT_RAW == CONFIG_SL_LDR_DARK_RAW)
        return ESP_ERR_INVALID_ARG;

    button_events = xQueueCreate(BUTTON_EVENT_QUEUE_LEN, sizeof(uint32_t));
    if (button_events == NULL)
        return ESP_ERR_NO_MEM;

    gpio_config_t buttons = {
        .pin_bit_mask = (1ULL << CONFIG_SL_POWER_GPIO) | (1ULL << CONFIG_SL_MODE_GPIO),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_ANYEDGE,
    };
    esp_err_t err = gpio_config(&buttons);
    if (err != ESP_OK)
        return err;

    err = gpio_install_isr_service(0);
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE)
        return err;
    err = gpio_isr_handler_add(CONFIG_SL_POWER_GPIO, gpio_isr_handler,
                               (void *)(uintptr_t)CONFIG_SL_POWER_GPIO);
    if (err != ESP_OK)
        return err;
    err = gpio_isr_handler_add(CONFIG_SL_MODE_GPIO, gpio_isr_handler,
                               (void *)(uintptr_t)CONFIG_SL_MODE_GPIO);
    if (err != ESP_OK)
        return err;

    adc_oneshot_unit_init_cfg_t unit = {.unit_id = ADC_UNIT_1};
    err = adc_oneshot_new_unit(&unit, &adc);
    if (err != ESP_OK)
        return err;

    adc_oneshot_chan_cfg_t channel = {.atten = ADC_ATTEN_DB_12, .bitwidth = ADC_BITWIDTH_12};
    err = adc_oneshot_config_channel(adc, CONFIG_SL_POT_ADC, &channel);
    if (err != ESP_OK)
        return err;
    err = adc_oneshot_config_channel(adc, CONFIG_SL_LDR_ADC, &channel);
    if (err != ESP_OK)
        return err;

    return xTaskCreate(input_task, "inputs", 3072, NULL, 4, NULL) == pdPASS ? ESP_OK : ESP_ERR_NO_MEM;
}
