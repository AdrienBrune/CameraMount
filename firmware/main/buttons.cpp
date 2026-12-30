#include "buttons.hpp"
#include "debug.hpp"
#include "led.hpp"
#include "zigbee.hpp"

#include <driver/gpio.h>

#define FACTORY_RESET_PRESS_MS 5000
#define DEBOUNCE_MS 30
#define POLL_MS 20

constexpr gpio_num_t ZB_BTN_PIN = GPIO_NUM_22;

namespace button {

struct Button {
    gpio_num_t pin;
    bool raw = false;
    bool pressed = false;
    TickType_t rawChange = 0;
    TickType_t pressStart = 0;
    bool armed = false;
    bool longPress = false;
};

static TaskHandle_t s_buttonTask = NULL;

static Button buttons[] = {
    { ZB_BTN_PIN }
    // new buttons can be added here if needed
};

static void IRAM_ATTR button_isr_handler(void* arg)
{
    BaseType_t woken = pdFALSE;
    vTaskNotifyGiveFromISR(s_buttonTask, &woken);
    portYIELD_FROM_ISR(woken);
}

static void onPress(Button& b)
{
    DebugLogger::GetInstance().print(DEBUG_HARDWARE, DEBUG_INFO, "button pressed");

    if (b.pin == ZB_BTN_PIN)
    {
        DebugLogger::GetInstance().print(DEBUG_HARDWARE, DEBUG_INFO, "Action: Zigbee button pressed");
    }
}

static void onRelease(Button& b, TickType_t releaseTicks)
{
    uint32_t duration_ms = pdTICKS_TO_MS(releaseTicks - b.pressStart);
    DebugLogger::GetInstance().print(DEBUG_HARDWARE, DEBUG_INFO, "button released after %lu ms", duration_ms);

    if (b.pin == ZB_BTN_PIN)
    {
        if (b.longPress)
        {
            DebugLogger::GetInstance().print(DEBUG_HARDWARE, DEBUG_INFO, "Action: Long press detected (Factory Reset)");
            zigbee::startFactoryReset();
        }
    }
}

void task_button(void*)
{
    s_buttonTask = xTaskGetCurrentTaskHandle();

    gpio_config_t io_conf = {
        .pin_bit_mask = (1ULL << ZB_BTN_PIN),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_ANYEDGE
    };
    if(gpio_config(&io_conf) != ESP_OK)
    {
        DebugLogger::GetInstance().print(DEBUG_HARDWARE, DEBUG_ERROR, "Failed to configure button GPIO");
    }

    TickType_t now = xTaskGetTickCount();
    for (Button& b : buttons)
    {
        b.raw = b.pressed = (gpio_get_level(b.pin) == 0);
        b.rawChange = b.pressStart = now;
        b.armed = false;
    }

    if (gpio_install_isr_service(0) != ESP_OK)
    {
        DebugLogger::GetInstance().print(DEBUG_HARDWARE, DEBUG_ERROR, "Failed to install GPIO ISR service");
        vTaskDelete(NULL);
        return;
    }
    for (Button& b : buttons)
    {
        if (gpio_isr_handler_add(b.pin, button_isr_handler, NULL) != ESP_OK)
        {
            DebugLogger::GetInstance().print(DEBUG_HARDWARE, DEBUG_ERROR, "Failed to add GPIO ISR handler");
            vTaskDelete(NULL);
            return;
        }
    }

    while (1)
    {
        bool active = false;
        for (const Button& b : buttons)
        {
            active |= b.pressed || (b.raw != b.pressed);
        }
        ulTaskNotifyTake(pdTRUE, active ? pdMS_TO_TICKS(POLL_MS) : portMAX_DELAY);

        now = xTaskGetTickCount();
        for (Button& b : buttons)
        {
            bool raw = (gpio_get_level(b.pin) == 0);
            if (raw != b.raw)
            {
                b.raw = raw;
                b.rawChange = now;
            }

            if (b.raw != b.pressed && (now - b.rawChange) >= pdMS_TO_TICKS(DEBOUNCE_MS))
            {
                b.pressed = b.raw;
                if (b.pressed)
                {
                    b.pressStart = b.rawChange;
                    b.armed = true;
                    b.longPress = false;
                    onPress(b);
                }
                else if (b.armed)
                {
                    b.armed = false;
                    onRelease(b, b.rawChange);
                }
            }

            if (b.pin == ZB_BTN_PIN && b.pressed && b.armed && !b.longPress && (now - b.pressStart) >= pdMS_TO_TICKS(FACTORY_RESET_PRESS_MS))
            {
                b.longPress = true;
                DebugLogger::GetInstance().print(DEBUG_HARDWARE, DEBUG_INFO, "Long press reached, release to factory reset");
                if (led::Led* zbLed = led::LedHandler::GetInstance().GetLed(led::ZB_LED_PIN))
                {
                    zbLed->Request(led::eOperation::blink_10);
                }
            }
        }
    }
}

} // namespace button