#include "sensor.h"
#include <Wire.h>
#include <Adafruit_Sensor.h>
#include "Adafruit_BME680.h"
#include <esp_task_wdt.h>

#define BME_SDA        48
#define BME_SCL        47
#define BME_I2C_ADDR   0x77

#define MAX_FAILURES_BEFORE_RECOVERY  5

static Adafruit_BME680 bme;
static bool sensorInitialized   = false;
static int  consecutiveFailures = 0;

static void configureBME680() {
    bme.setTemperatureOversampling(BME680_OS_8X);
    bme.setHumidityOversampling(BME680_OS_2X);
    bme.setPressureOversampling(BME680_OS_4X);
    bme.setIIRFilterSize(BME680_FILTER_SIZE_3);
    bme.setGasHeater(320, 150);
}

void setupSensor() {
    Wire.begin(BME_SDA, BME_SCL);

    Serial.printf("[Sensor] Init BME680 @ I2C 0x%02X (SDA=%d SCL=%d)...\n",
                  BME_I2C_ADDR, BME_SDA, BME_SCL);

    if (!bme.begin(BME_I2C_ADDR)) {
        Serial.println("[Sensor] ERROR: BME680 not found!");
        Serial.println("[Sensor]        Check wiring, power, and I2C address (0x76 or 0x77).");
        sensorInitialized = false;
        return;
    }

    configureBME680();
    sensorInitialized   = true;
    consecutiveFailures = 0;
    Serial.println("[Sensor] BME680 initialized OK.");
    Serial.println("[Sensor] NOTE: Gas resistance readings need ~30 min warm-up to stabilize.");
}

bool isSensorInitialized() {
    return sensorInitialized;
}

SensorData readSensorData() {
    SensorData data = {0.0f, 0.0f, 0.0f, 0.0f, false};

    if (!sensorInitialized) {
        return data;
    }

    if (!bme.performReading()) {
        consecutiveFailures++;
        Serial.printf("[Sensor] Read failed (%d/%d consecutive failures).\n",
                      consecutiveFailures, MAX_FAILURES_BEFORE_RECOVERY);

        if (consecutiveFailures >= MAX_FAILURES_BEFORE_RECOVERY) {
            Serial.println("[Sensor] Attempting I2C bus recovery...");
            Wire.end();
            delay(100);
            esp_task_wdt_reset();
            Wire.begin(BME_SDA, BME_SCL);
            delay(50);

            if (bme.begin(BME_I2C_ADDR)) {
                configureBME680();
                sensorInitialized   = true;
                consecutiveFailures = 0;
                Serial.println("[Sensor] I2C recovery successful.");
            } else {
                sensorInitialized = false;
                Serial.println("[Sensor] I2C recovery FAILED. Sensor offline.");
            }
        }
        return data;
    }

    float temp = bme.temperature;
    float hum  = bme.humidity;
    float pres = bme.pressure / 100.0f;
    float gas  = bme.gas_resistance;

    if (temp > 34.5f && temp < 34.7f &&
        hum > 99.9f &&
        pres > 635.0f && pres < 636.0f &&
        gas < 1.0f) {
        Serial.println("[Sensor] *** GARBAGE DATA DETECTED! RESETTING SENSOR ONLY... ***");

        Wire.end();
        delay(100);

        Wire.begin(BME_SDA, BME_SCL);
        delay(50);

        if (bme.begin(BME_I2C_ADDR)) {
            configureBME680();
            Serial.println("[Sensor] *** SENSOR RECOVERED SUCCESSFULLY ***");
        } else {
            sensorInitialized = false;
            Serial.println("[Sensor] *** SENSOR RECOVERY FAILED ***");
        }

        return data;
    }

    consecutiveFailures  = 0;
    data.temperature     = temp;
    data.humidity        = hum;
    data.pressure        = pres;
    data.gas_resistance  = gas;
    data.valid           = true;

    Serial.printf("[Sensor] T:%.2f C  H:%.2f %%  P:%.2f hPa  Gas:%.2f kOhm\n",
                  data.temperature,
                  data.humidity,
                  data.pressure,
                  data.gas_resistance / 1000.0f);
    return data;
}