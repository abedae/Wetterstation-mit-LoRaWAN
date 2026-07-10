#include "gps.h"
#include <TinyGPS++.h>
#include <esp_task_wdt.h>

#define VGNSS_CTRL_PIN   34
#define GPS_RX_PIN       39
#define GPS_TX_PIN       38
#define GPS_RST_PIN      42
#define GPS_WAKE_PIN     40
#define GPS_BAUD         9600

#define GPS_RX_BUFFER_SIZE  512

#define GPS_MIN_SATELLITES    3
#define GPS_MAX_AGE_MS        5000
#define GPS_MAX_HDOP_X100     500

static TinyGPSPlus    tinyGPS;
static HardwareSerial GPSSerial(1);

void setupGPS() {
    Serial.println("[GPS] Initializing L76K GNSS module...");

    pinMode(VGNSS_CTRL_PIN, OUTPUT);
    digitalWrite(VGNSS_CTRL_PIN, LOW);
    delay(100);

    pinMode(GPS_WAKE_PIN, OUTPUT);
    digitalWrite(GPS_WAKE_PIN, HIGH);

    pinMode(GPS_RST_PIN, OUTPUT);
    digitalWrite(GPS_RST_PIN, LOW);
    delay(50);
    digitalWrite(GPS_RST_PIN, HIGH);
    delay(300);

    GPSSerial.setRxBufferSize(GPS_RX_BUFFER_SIZE);
    GPSSerial.begin(GPS_BAUD, SERIAL_8N1, GPS_RX_PIN, GPS_TX_PIN);

    Serial.println("[GPS] L76K GNSS initialized.");
    Serial.println("[GPS] ============================================================");
    Serial.println("[GPS]  IMPORTANT: Indoor GPS fix is very unlikely.");
    Serial.println("[GPS]  For a real fix, test near a window or outdoors.");
    Serial.println("[GPS]  Cold-start TTFF (time to first fix): 1–3 min outdoors.");
    Serial.println("[GPS]  While searching, 'valid=false' in data is expected.");
    Serial.println("[GPS] ============================================================");
}

GpsData readGPSData() {
    GpsData data = {0.0f, 0.0f, 0.0f, 0, 99.99f, UINT32_MAX, false};

    while (GPSSerial.available() > 0) {
        tinyGPS.encode(GPSSerial.read());
    }

    data.satellites = tinyGPS.satellites.isValid()
                      ? (int)tinyGPS.satellites.value()
                      : 0;

    data.hdop = tinyGPS.hdop.isValid()
                ? (float)tinyGPS.hdop.value() / 100.0f
                : 99.99f;

    data.locationAge = tinyGPS.location.isValid()
                       ? tinyGPS.location.age()
                       : UINT32_MAX;

    bool locationValid = tinyGPS.location.isValid();
    bool ageOK         = (tinyGPS.location.age() < GPS_MAX_AGE_MS);
    bool satsOK        = (data.satellites >= GPS_MIN_SATELLITES);
    bool hdopOK        = tinyGPS.hdop.isValid()
                         && (tinyGPS.hdop.value() <= GPS_MAX_HDOP_X100);

    if (locationValid && ageOK && satsOK && hdopOK) {
        data.latitude  = (float)tinyGPS.location.lat();
        data.longitude = (float)tinyGPS.location.lng();
        data.altitude  = tinyGPS.altitude.isValid()
                         ? (float)tinyGPS.altitude.meters()
                         : 0.0f;
        data.valid     = true;
    }

    return data;
}

void debugGPS() {
    Serial.println("[GPS] ── Debug ──────────────────────────────────");
    Serial.printf( "[GPS]  Chars processed  : %lu\n", tinyGPS.charsProcessed());
    Serial.printf( "[GPS]  Sentences w/ fix : %lu\n", tinyGPS.sentencesWithFix());
    Serial.printf( "[GPS]  Failed checksums : %lu\n", tinyGPS.failedChecksum());
    Serial.printf( "[GPS]  Satellites       : %d (%s)\n",
                   tinyGPS.satellites.isValid() ? (int)tinyGPS.satellites.value() : -1,
                   tinyGPS.satellites.isValid() ? "valid" : "no data yet");

    if (tinyGPS.hdop.isValid()) {
        Serial.printf("[GPS]  HDOP             : %.2f\n",
                      (float)tinyGPS.hdop.value() / 100.0f);
    } else {
        Serial.println("[GPS]  HDOP             : not yet received");
    }

    if (tinyGPS.location.isValid()) {
        Serial.printf("[GPS]  Location         : %.6f, %.6f  (age: %lu ms)\n",
                      tinyGPS.location.lat(),
                      tinyGPS.location.lng(),
                      tinyGPS.location.age());
    } else {
        Serial.println("[GPS]  Location         : no fix yet");
    }

    Serial.printf("[GPS]  Altitude         : %s\n",
                  tinyGPS.altitude.isValid()
                  ? String(tinyGPS.altitude.meters(), 1).c_str()
                  : "no data");

    if (tinyGPS.charsProcessed() < 10) {
        Serial.println("[GPS]  !! Very few chars received — check wiring/power !!");
    }
    Serial.println("[GPS] ────────────────────────────────────────────");
}