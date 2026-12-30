#pragma once

#include <cstdint>
#include <stdio.h>
#include <esp_err.h>

namespace zigbee {

#define ZB_EP 1

bool isConnected();
esp_err_t initZigbee();
esp_err_t initDevice();
void startFactoryReset();

void sendServoPosition(uint32_t position);

void task_zigbee(void*);

}
