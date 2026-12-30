#include "led.hpp"

namespace led {

static constexpr uint32_t BLINK_DELAY_MS = 100;
static constexpr uint32_t POLL_MS = 50;

bool Led::Init(gpio_num_t pin)
{
    gpio_config_t io_conf{};
    io_conf.pin_bit_mask = 1ULL << pin;
    io_conf.mode         = GPIO_MODE_OUTPUT;
    io_conf.pull_up_en   = GPIO_PULLUP_DISABLE;
    io_conf.pull_down_en = GPIO_PULLDOWN_DISABLE;
    io_conf.intr_type    = GPIO_INTR_DISABLE;

    if (gpio_config(&io_conf) != ESP_OK)
    {
        DebugLogger::GetInstance().print(DEBUG_HARDWARE, DEBUG_ERROR, "Failed to configure led control GPIO");
        return false;
    }

    m_pin = pin;
    Set(LED_OFF);
    return true;
}

void Led::Request(eOperation operation)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    m_requestQueue.push_back(operation);
}

eOperation Led::TakeNextOperation()
{
    std::lock_guard<std::mutex> lock(m_mutex);
    if (m_requestQueue.empty())
    {
        return eOperation::none;
    }
    eOperation operation = m_requestQueue.front();
    m_requestQueue.erase(m_requestQueue.begin());
    return operation;
}

void Led::ProcessNext()
{
    switch (TakeNextOperation())
    {
        case eOperation::none:
            break;
        case eOperation::turn_on:
            Set(LED_ON);
            break;
        case eOperation::turn_off:
            Set(LED_OFF);
            break;
        case eOperation::blink_1:
            Blink(1);
            break;
        case eOperation::blink_3:
            Blink(3);
            break;
        case eOperation::blink_10:
            Blink(10);
            break;
        default:
            DebugLogger::GetInstance().print(DEBUG_HARDWARE, DEBUG_WARNING, "Unknown LED operation requested");
            break;
    }
}

void Led::Set(uint8_t level)
{
    gpio_set_level(m_pin, level);
    m_state = level;
}

void Led::Blink(uint8_t times)
{
    const uint8_t initial = m_state;
    const uint8_t inverted = (initial == LED_ON) ? LED_OFF : LED_ON;

    for (uint8_t i = 0; i < times; ++i)
    {
        Set(inverted);
        vTaskDelay(pdMS_TO_TICKS(BLINK_DELAY_MS));
        Set(initial);
        vTaskDelay(pdMS_TO_TICKS(BLINK_DELAY_MS));
    }
}

Led* LedHandler::GetLed(gpio_num_t pin)
{
    auto it = m_leds.find(pin);
    return (it != m_leds.end()) ? &it->second : nullptr;
}

bool LedHandler::RegisterLed(gpio_num_t pin)
{
    UnregisterLed(pin);

    // Built in place: Led is not copyable
    if (!m_leds[pin].Init(pin))
    {
        UnregisterLed(pin);
        return false;
    }

    DebugLogger::GetInstance().print(DEBUG_HARDWARE, DEBUG_INFO, "new LED registered, pin %d", pin);
    return true;
}

void LedHandler::UnregisterLed(gpio_num_t pin)
{
    auto it = m_leds.find(pin);
    if (it == m_leds.end())
        return;

    m_leds.erase(pin);
    DebugLogger::GetInstance().print(DEBUG_HARDWARE, DEBUG_INFO, "LED unregistered, pin %d", pin);
}

void LedHandler::ProcessAll()
{
    for (auto& entry : m_leds)
    {
        entry.second.ProcessNext();
    }
}

void task_led(void*)
{
    LedHandler& handler = LedHandler::GetInstance();

    Led* led = handler.GetLed(ZB_LED_PIN);
    if (led)
    {
        led->Request(led::eOperation::turn_off);
    }

    while (1)
    {
        handler.ProcessAll();
        vTaskDelay(pdMS_TO_TICKS(POLL_MS));
    }
}

} // namespace led
