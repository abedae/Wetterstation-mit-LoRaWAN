#include <Arduino.h>
#include <OneButton.h>
#include <esp_task_wdt.h>

#include "sensor.h"
#include "gps.h"
#include "lorawan.h"
#include "display.h"

#define PRG_BUTTON_PIN  0

static OneButton button(PRG_BUTTON_PIN, true);

static int       displayMode = 0;
static const int NUM_PAGES   = 3;

static const unsigned long SENSOR_INTERVAL_MS    = 10000;
static const unsigned long DISPLAY_INTERVAL_MS   = 500;
static const unsigned long LORA_TX_INTERVAL_MS   = 120000;
static const unsigned long GPS_DEBUG_INTERVAL_MS = 10000;

static const uint32_t WDT_TIMEOUT_S = 60;

static unsigned long lastSensorRead    = 0;
static unsigned long lastDisplayUpdate = 0;
static unsigned long lastLoRaSend      = 0;
static unsigned long lastGpsDebug      = 0;

static SensorData sData;
static GpsData    gData;

void handleClick() {
    displayMode = (displayMode + 1) % NUM_PAGES;
    Serial.printf("[BTN] Next Page: %d\n", displayMode);
}

void handleLongPress() {
    Serial.println("[BTN] *** LONG PRESS DETECTED - FORCE SENDING ***");
    lastLoRaSend = millis() - LORA_TX_INTERVAL_MS;
}

void setup() {
    Serial.begin(115200);
    delay(500);

    Serial.println("=========================================");
    Serial.println("  Heltec V4 - Long Press Mode (1s)");
    Serial.println("=========================================");

    esp_task_wdt_init(WDT_TIMEOUT_S, true);
    esp_task_wdt_add(NULL);

    setupDisplay();
    esp_task_wdt_reset();

    setupSensor();
    esp_task_wdt_reset();

    setupGPS();
    esp_task_wdt_reset();

    button.attachClick(handleClick);
    button.attachLongPressStart(handleLongPress);
    button.setLongPressIntervalMs(1000);

    setupLoRaWAN();
    esp_task_wdt_reset();

    Serial.println("[Main] 1 Click = Change Page | Long Press (1s) = Force TX");
}

void loop() {
    esp_task_wdt_reset();

    button.tick();

    gData = readGPSData();

    if (millis() - lastSensorRead >= SENSOR_INTERVAL_MS) {
        sData = readSensorData();
        lastSensorRead = millis();
    }

    if (millis() - lastDisplayUpdate >= DISPLAY_INTERVAL_MS) {
        updateDisplay(sData, gData, getLoRaStatus(), displayMode);
        lastDisplayUpdate = millis();
    }

    if (millis() - lastLoRaSend >= LORA_TX_INTERVAL_MS) {
        Serial.println("[LoRa] Sending update...");
        gData = readGPSData();
        sendLoRaPacket(sData, gData);
        lastLoRaSend = millis();
        esp_task_wdt_reset();
    }

    checkAndRetryJoin();

    if (millis() - lastGpsDebug >= GPS_DEBUG_INTERVAL_MS) {
        debugGPS();
        lastGpsDebug = millis();
    }
}