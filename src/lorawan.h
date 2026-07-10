#pragma once
#include <Arduino.h>
#include "sensor.h"
#include "gps.h"

struct LoRaStatus {
    bool          joined;
    uint16_t      packetCounter;
    int           lastSendResult;
    unsigned long lastSendTime;
};

void       setupLoRaWAN();
void       checkAndRetryJoin();
bool       sendLoRaPacket(const SensorData& sData, const GpsData& gData);
bool       isLoRaJoined();
LoRaStatus getLoRaStatus();