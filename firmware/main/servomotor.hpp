#pragma once

#include <stdint.h>
#include <atomic>
#include <driver/gpio.h>
#include <algorithm>

#include "debug.hpp"

#define UNINITIALIZED (gpio_num_t)0xFF

namespace servomotor {

class ServoMotor
{
public:
    inline static ServoMotor& GetInstance()
    {
        static ServoMotor instance;
        return instance;
    }

    ServoMotor(const ServoMotor&) = delete;
    ServoMotor& operator=(const ServoMotor&) = delete;
    ServoMotor(ServoMotor&&) = delete;
    ServoMotor& operator=(ServoMotor&&) = delete;

private:
    ServoMotor():
        m_targetAngle(0),
        m_pin(UNINITIALIZED)
    {}
    ~ServoMotor(){}

public:
    void Init(uint32_t pin);
    void _ApplyAngle(uint32_t angle);
    
    inline uint32_t GetTargetAngle()
    {
        return m_targetAngle.load();
    }
    inline void SetTargetAngle(uint32_t angle)
    {
        DebugLogger::GetInstance().print(DEBUG_SERVO, DEBUG_INFO, "new target angle to set: %lu°", angle);
        uint32_t targetAngle = std::clamp(angle, 0UL, 180UL);
        m_targetAngle.store(targetAngle);
    }

private:
    std::atomic<uint32_t> m_targetAngle;
    gpio_num_t m_pin;
};

void task_servomotor(void*);

};