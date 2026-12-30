#pragma once

#include "debug.hpp"

#include <driver/gpio.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <cstdint>
#include <map>
#include <mutex>
#include <vector>

namespace led {

constexpr gpio_num_t ZB_LED_PIN = GPIO_NUM_23;

constexpr uint8_t LED_ON  = 1;
constexpr uint8_t LED_OFF = 0;

enum class eOperation
{
    turn_on,
    turn_off,
    blink_1,
    blink_3,
    blink_10,
    none
};

class Led
{
public:
    Led() = default;
    Led(const Led&) = delete;
    Led& operator=(const Led&) = delete;

    bool Init(gpio_num_t pin);
    void Request(eOperation operation);
    void ProcessNext();

private:
    eOperation TakeNextOperation();
    void Set(uint8_t level);
    void Blink(uint8_t times);

    gpio_num_t m_pin = GPIO_NUM_NC;
    uint8_t m_state = LED_OFF;
    std::mutex m_mutex;
    std::vector<eOperation> m_requestQueue;
};

class LedHandler
{
public:
    static LedHandler& GetInstance()
    {
        static LedHandler instance;
        return instance;
    }

    LedHandler(const LedHandler&) = delete;
    LedHandler& operator=(const LedHandler&) = delete;

    Led* GetLed(gpio_num_t pin);
    bool RegisterLed(gpio_num_t pin);
    void UnregisterLed(gpio_num_t pin);

    void ProcessAll();

private:
    LedHandler() = default;

    std::map<gpio_num_t, Led> m_leds;
};

void task_led(void*);

} // namespace led
