#pragma once
#include <Arduino.h>
#include "sensor.h"
#include "gps.h"
#include "lorawan.h" 

void setupDisplay();
void updateDisplay(const SensorData& sData,
                   const GpsData&    gData,
                   const LoRaStatus& lStatus,
                   int               mode);