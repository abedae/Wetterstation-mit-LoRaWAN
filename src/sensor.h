#pragma once
#include <Arduino.h>

struct SensorData {
    float temperature;
    float humidity;
    float pressure;
    float gas_resistance;
    bool  valid;
};

void       setupSensor();
SensorData readSensorData();
bool       isSensorInitialized();