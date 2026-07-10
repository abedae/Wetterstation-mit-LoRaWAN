#include "lorawan.h"
#include <SPI.h>
#include <RadioLib.h>
#include <esp_task_wdt.h>

#define LORA_SCK_PIN    9
#define LORA_MISO_PIN   11
#define LORA_MOSI_PIN   10
#define LORA_NSS_PIN    8
#define LORA_RST_PIN    12
#define LORA_DIO1_PIN   14
#define LORA_BUSY_PIN   13

#define FEM_EN_PIN      2
#define FEM_PA_PIN      46

#define MAX_JOIN_ATTEMPTS_SETUP      3
#define JOIN_RETRY_DELAY_SETUP_S     10
#define JOIN_RETRY_INTERVAL_MS       (5UL * 60UL * 1000UL)

static uint64_t joinEUI = /*please put */0/*"YOUR_JOIN_EUI"*/;
static uint64_t devEUI  = /*please put */0/*"YOUR_DEVICE_EUI"*/;
static uint8_t  appKey[] = {/*please put */0/*"YOUR_APP_KEY"*/};

static SX1262      radio = new Module(LORA_NSS_PIN, LORA_DIO1_PIN,
                                      LORA_RST_PIN, LORA_BUSY_PIN);
static LoRaWANNode node(&radio, &EU868);

static LoRaStatus    loraStatus       = {false, 0, 0, 0};
static bool          radioInitialized = false;
static unsigned long lastJoinAttempt  = 0;

struct __attribute__((packed)) LoRaPayload {
    int16_t  temperature;
    uint16_t humidity;
    uint16_t pressure;
    uint16_t gas_kohm;
    int32_t  latitude;
    int32_t  longitude;
    int16_t  altitude;
    uint8_t  satellites;
    uint16_t hdop;
    uint16_t packet_counter;
    uint8_t  flags;
};

static_assert(sizeof(LoRaPayload) == 24, "LoRaPayload size mismatch!");

static bool attemptSingleJoin() {
    esp_task_wdt_reset();
    int state = node.activateOTAA();
    esp_task_wdt_reset();

    if (state == RADIOLIB_LORAWAN_NEW_SESSION) {
        Serial.println("[LoRa] *** JOIN SUCCESS — new session established! ***");
        loraStatus.joined = true;
        lastJoinAttempt   = millis();
        return true;
    }

    if (state == RADIOLIB_LORAWAN_SESSION_RESTORED) {
        Serial.println("[LoRa] *** JOIN SUCCESS — previous session restored from NVS! ***");
        loraStatus.joined = true;
        lastJoinAttempt   = millis();
        return true;
    }

    Serial.printf("[LoRa] Join failed — RadioLib code: %d\n", state);
    lastJoinAttempt = millis();
    return false;
}

void setupLoRaWAN() {
    pinMode(FEM_EN_PIN, OUTPUT);
    digitalWrite(FEM_EN_PIN, HIGH);

    SPI.begin(LORA_SCK_PIN, LORA_MISO_PIN, LORA_MOSI_PIN, LORA_NSS_PIN);

    int state = radio.begin();

    if (state != RADIOLIB_ERR_NONE) {
        Serial.printf("[LoRa] SX1262 init FAILED (code %d). LoRa offline.\n", state);
        radioInitialized = false;
        return;
    }

    radioInitialized = true;
    Serial.println("[LoRa] SX1262 radio initialized OK.");

    radio.setRfSwitchPins(RADIOLIB_NC, FEM_PA_PIN);

    state = node.beginOTAA(joinEUI, devEUI, nullptr, appKey);

    if (state != RADIOLIB_ERR_NONE) {
        Serial.printf("[LoRa] beginOTAA failed (code %d). Check credentials.\n", state);
        radioInitialized = false;
        return;
    }

    Serial.println("[LoRa] OTAA parameters set (LoRaWAN 1.0.2, EU868).");

    for (int attempt = 1; attempt <= MAX_JOIN_ATTEMPTS_SETUP; attempt++) {
        Serial.printf("[LoRa] Join attempt %d / %d ...\n",
                      attempt, MAX_JOIN_ATTEMPTS_SETUP);

        if (attemptSingleJoin()) {
            return;
        }

        if (attempt < MAX_JOIN_ATTEMPTS_SETUP) {
            Serial.printf("[LoRa] Waiting %d s before next attempt. "
                          "Device continues in offline mode.\n",
                          JOIN_RETRY_DELAY_SETUP_S);

            for (int i = 0; i < JOIN_RETRY_DELAY_SETUP_S; i++) {
                esp_task_wdt_reset();
                delay(1000);
            }
        }
    }

    Serial.println("[LoRa] All boot-time join attempts failed.");
    Serial.println("[LoRa] Running in OFFLINE mode — sensor + GPS still active.");
    Serial.printf("[LoRa] Periodic rejoin every %lu min.\n",
                  JOIN_RETRY_INTERVAL_MS / 60000UL);
}

void checkAndRetryJoin() {
    if (loraStatus.joined || !radioInitialized) return;
    if (millis() - lastJoinAttempt < JOIN_RETRY_INTERVAL_MS) return;

    Serial.println("[LoRa] Periodic rejoin attempt...");
    attemptSingleJoin();
}

bool sendLoRaPacket(const SensorData& sData, const GpsData& gData) {
    if (!loraStatus.joined) {
        Serial.println("[LoRa] Not joined — skipping TX.");
        return false;
    }

    loraStatus.packetCounter++;

    LoRaPayload payload = {};

    payload.temperature = sData.valid
                          ? (int16_t)roundf(sData.temperature * 100.0f)
                          : 0;

    payload.humidity = sData.valid
                       ? (uint16_t)roundf(sData.humidity * 100.0f)
                       : 0;

    payload.pressure = sData.valid
                       ? (uint16_t)roundf(sData.pressure * 10.0f)
                       : 0;

    payload.gas_kohm = sData.valid
                       ? (uint16_t)(sData.gas_resistance / 1000.0f)
                       : 0;

    payload.latitude = gData.valid
                       ? (int32_t)roundf(gData.latitude * 100000.0f)
                       : 0;

    payload.longitude = gData.valid
                        ? (int32_t)roundf(gData.longitude * 100000.0f)
                        : 0;

    payload.altitude = gData.valid
                       ? (int16_t)roundf(gData.altitude * 10.0f)
                       : 0;

    payload.satellites = (uint8_t)constrain(gData.satellites, 0, 255);
    payload.hdop = (uint16_t)(gData.hdop * 100.0f);

    payload.packet_counter = loraStatus.packetCounter;

    payload.flags = 0;

    if (sData.valid) {
        payload.flags |= 0x01;
    }

    if (gData.valid) {
        payload.flags |= 0x02;
    }

    if (loraStatus.joined) {
        payload.flags |= 0x04;
    }

    Serial.printf("[LoRa] TX #%u  %zu bytes  flags=0x%02X  "
                  "sensor=%s  gps=%s\n",
                  loraStatus.packetCounter,
                  sizeof(LoRaPayload),
                  payload.flags,
                  sData.valid ? "OK" : "INVALID",
                  gData.valid ? "FIX" : "NO FIX");

    esp_task_wdt_reset();

    int state = node.sendReceive(
        (uint8_t*)&payload,
        sizeof(LoRaPayload),
        1,
        false
    );

    esp_task_wdt_reset();

    bool txOK = (state >= RADIOLIB_ERR_NONE);

    if (txOK) {
        Serial.printf("[LoRa] Packet #%u sent OK (state=%d).\n",
                      loraStatus.packetCounter, state);

        loraStatus.lastSendResult = 0;
        loraStatus.lastSendTime   = millis();
        return true;
    }

    Serial.printf("[LoRa] Send FAILED (RadioLib code: %d)\n", state);
    loraStatus.lastSendResult = state;

    if (state == RADIOLIB_ERR_NETWORK_NOT_JOINED) {
        loraStatus.joined = false;
        Serial.println("[LoRa] Session lost — will rejoin on next retry cycle.");
    }

    return false;
}

bool isLoRaJoined() {
    return loraStatus.joined;
}

LoRaStatus getLoRaStatus() {
    return loraStatus;
}