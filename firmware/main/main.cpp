#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <nvs_flash.h>
#include <driver/gpio.h>

#include "pers_mem.hpp"
#include "debug.hpp"
#include "buttons.hpp"
#include "led.hpp"
#include "servomotor.hpp"
#include "zigbee.hpp"

constexpr gpio_num_t RF_POWER_PIN = GPIO_NUM_3;
constexpr gpio_num_t RF_SELECT_PIN = GPIO_NUM_14;

extern "C" void app_main(void)
{
    // Setup RF antenna - seeed studio ESP32C6 specific
    gpio_config_t io_conf = {
        .pin_bit_mask = (1ULL << RF_POWER_PIN) | (1ULL << RF_SELECT_PIN),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE
    };
    if (gpio_config(&io_conf) != ESP_OK)
    {
        vTaskDelay(pdMS_TO_TICKS(5000));
        DebugLogger::GetInstance().print(DEBUG_HARDWARE, DEBUG_ERROR, "Setup RF antenna failure");
    }
    if (gpio_set_level(RF_POWER_PIN, 0) != ESP_OK)
    {
        vTaskDelay(pdMS_TO_TICKS(5000));
        DebugLogger::GetInstance().print(DEBUG_HARDWARE, DEBUG_ERROR, "Set RF power pin failure");
    }
    if (gpio_set_level(RF_SELECT_PIN, 0) != ESP_OK)
    {
        vTaskDelay(pdMS_TO_TICKS(5000));
        DebugLogger::GetInstance().print(DEBUG_HARDWARE, DEBUG_ERROR, "Set RF select pin failure");
    }

    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND)
    {
        DebugLogger::GetInstance().print(DEBUG_HARDWARE, DEBUG_ERROR, "NVS flash init");
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    if (err != ESP_OK)
    {
        vTaskDelay(pdMS_TO_TICKS(5000));
        DebugLogger::GetInstance().print(DEBUG_HARDWARE, DEBUG_ERROR, "NVS init failure, program stopped");
        return;
    }

    Memory::GetMemory().Load();

    led::LedHandler::GetInstance().RegisterLed(led::ZB_LED_PIN);

    DebugLogger::GetInstance().print(DEBUG_GENERIC, DEBUG_INFO, "init completed");

    xTaskCreate(servomotor::task_servomotor, "servomotor", 4096, NULL, 3, NULL);
    xTaskCreate(button::task_button, "buttons", 4096, NULL, 2, NULL);
    xTaskCreate(led::task_led, "led", 4096, NULL, 1, NULL);
    xTaskCreate(zigbee::task_zigbee, "zigbee", 8192, NULL, 4, NULL);
}
