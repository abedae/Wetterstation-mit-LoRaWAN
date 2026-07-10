#pragma once
#include <Arduino.h>

struct GpsData {
    float    latitude;
    float    longitude;
    float    altitude;     
    int      satellites;    
    float    hdop;          
    uint32_t locationAge;   
    bool     valid;          
};

void    setupGPS();
GpsData readGPSData();
void    debugGPS();        