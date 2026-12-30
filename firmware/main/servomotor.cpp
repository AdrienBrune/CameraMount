#include "servomotor.hpp"
#include "pers_mem.hpp"
#include "zigbee.hpp"

#include <driver/ledc.h>

#define PWM_CHANNEL         LEDC_CHANNEL_0
#define PWM_TIMER           LEDC_TIMER_0
#define PWM_MODE            LEDC_LOW_SPEED_MODE // LEDC_HIGH_SPEED_MODE not available for this board
#define PWM_FREQ_HZ         50
#define PWM_RESOLUTION_BIT  LEDC_TIMER_16_BIT

#define MIN_PULSE_WIDTH_US  600     // 500 in DS
#define MAX_PULSE_WIDTH_US  2400    // 2500 in DS
#define PWM_WIDTH_US        20000   // 20 ms / 50Hz standard

#define MAX_ANGLE 180
#define MIN_ANGLE 0

constexpr gpio_num_t PWM_PIN = GPIO_NUM_21;

namespace servomotor {

void ServoMotor::Init(uint32_t pin)
{
    // Configure LEDC timer
    ledc_timer_config_t ledc_timer{};
    ledc_timer.duty_resolution = PWM_RESOLUTION_BIT;
    ledc_timer.freq_hz         = PWM_FREQ_HZ;
    ledc_timer.speed_mode      = PWM_MODE;
    ledc_timer.timer_num       = PWM_TIMER;
    ledc_timer.clk_cfg         = LEDC_AUTO_CLK;

    if (ledc_timer_config(&ledc_timer) != ESP_OK)
    {
        DebugLogger::GetInstance().print(DEBUG_HARDWARE, DEBUG_ERROR, "Failed to configure ledc_timer");
        return;
    }

    // Configure LEDC channel
    ledc_channel_config_t ledc_channel{};
    ledc_channel.channel    = PWM_CHANNEL;
    ledc_channel.duty       = 0;
    ledc_channel.gpio_num   = static_cast<int>(pin);
    ledc_channel.speed_mode = PWM_MODE;
    ledc_channel.hpoint     = 0;
    ledc_channel.timer_sel  = PWM_TIMER;

    if (ledc_channel_config(&ledc_channel) != ESP_OK)
    {
        DebugLogger::GetInstance().print(DEBUG_HARDWARE, DEBUG_ERROR, "Failed to configure ledc_channel");
        return;
    }

    DebugLogger::GetInstance().print(DEBUG_SERVO, DEBUG_INFO, "ServoMotor driver initialized");

    // must be set before _ApplyAngle, which does nothing while the pin is uninitialized
    m_pin = static_cast<gpio_num_t>(pin);

    // apply last angle
    uint32_t angle = Memory::GetMemory().Get<uint32_t>(DATA_ROTATION);
    SetTargetAngle(angle);
    _ApplyAngle(angle);
}

void ServoMotor::_ApplyAngle(uint32_t angle)
{
    if(m_pin == UNINITIALIZED)
    {
        DebugLogger::GetInstance().print(DEBUG_SERVO, DEBUG_ERROR, "ServoMotor driver uninitialized !");
        return;
    }

    if(angle > MAX_ANGLE)
    {
        DebugLogger::GetInstance().print(DEBUG_SERVO, DEBUG_ERROR, "Angle requested superior than %d degres, forced to %d degres", MAX_ANGLE, MAX_ANGLE);
        angle = MAX_ANGLE;
    }

    // angle to pulse width range [us]
    uint16_t pulse = MIN_PULSE_WIDTH_US + (uint32_t)angle * (MAX_PULSE_WIDTH_US - MIN_PULSE_WIDTH_US) / MAX_ANGLE;
    // pulse width to 16bit data word
    uint16_t word = (pulse * 65535) / PWM_WIDTH_US;

    // check word is in range
    if(word < 1638 || word > 8124)
    {
        DebugLogger::GetInstance().print(DEBUG_SERVO, DEBUG_ERROR, "Angle calculation failure : %d", word);
        return;
    }

    ESP_ERROR_CHECK(ledc_set_duty(PWM_MODE, PWM_CHANNEL, word));
    ESP_ERROR_CHECK(ledc_update_duty(PWM_MODE, PWM_CHANNEL));
    DebugLogger::GetInstance().print(DEBUG_SERVO, DEBUG_INFO, "%d degres applied (w:%d, p:%d[us])", angle, word, pulse);
}

void task_servomotor(void*)
{
    const uint64_t KEEP_ALIVE_TIMEOUT_MS = (uint64_t)(8*60*1000);
    const uint64_t STABLE_TIME_TIMEOUT_MS = (uint64_t)(60*1000);
    const uint32_t STEP = 5;
    const int PERIOD_MS = 50;

    ServoMotor& servo = ServoMotor::GetInstance();
    servo.Init(PWM_PIN);

    uint32_t savedAngle = Memory::GetMemory().Get<uint32_t>(DATA_ROTATION);
    uint32_t lastTarget = savedAngle;
    uint32_t currentAngle = lastTarget;
    TickType_t startTick = xTaskGetTickCount();
    TickType_t stableTick = xTaskGetTickCount();

    while (true)
    {
        uint32_t target = servo.GetTargetAngle();
        int error = static_cast<int>(target) - static_cast<int>(currentAngle);

        // new command received: restart the stability timer
        if(target != lastTarget)
        {
            lastTarget = target;
            stableTick = xTaskGetTickCount();
        }

        if(error != 0)
        {
            int sign = (error > 0) - (error < 0);
            if(abs(error) > STEP)
            {
                currentAngle += STEP * sign;
            }
            else
            {
                currentAngle = target;
            }
            servo._ApplyAngle(currentAngle);

            if(currentAngle == target)
            {
                startTick = xTaskGetTickCount();
                zigbee::sendServoPosition(currentAngle);
            }
        }

        // save position in flash only once it has been stable long enough (limits flash writes)
        if(currentAngle == target && target != savedAngle &&
           (xTaskGetTickCount() - stableTick) >= pdMS_TO_TICKS(STABLE_TIME_TIMEOUT_MS))
        {
            Memory::GetMemory().Set<uint32_t>(DATA_ROTATION, target);
            savedAngle = target;
        }

        if ((xTaskGetTickCount() - startTick) >= pdMS_TO_TICKS(KEEP_ALIVE_TIMEOUT_MS))
        {
            startTick = xTaskGetTickCount();
            zigbee::sendServoPosition(currentAngle);
        }

        vTaskDelay(pdMS_TO_TICKS(PERIOD_MS));
    }
}

} // namespace servo