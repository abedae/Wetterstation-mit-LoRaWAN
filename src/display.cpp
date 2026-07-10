#include "display.h"
#include <U8g2lib.h>

#define OLED_SDA  17
#define OLED_SCL  18
#define OLED_RST  21
#define VEXT_PIN  36

static U8G2_SSD1306_128X64_NONAME_F_SW_I2C
    u8g2(U8G2_R0, OLED_SCL, OLED_SDA, OLED_RST);

void setupDisplay() {
    pinMode(VEXT_PIN, OUTPUT);
    digitalWrite(VEXT_PIN, LOW);
    delay(50);

    u8g2.begin();
    u8g2.setFont(u8g2_font_6x10_tf);

    u8g2.clearBuffer();
    u8g2.setCursor(10, 14); u8g2.print("Heltec V4 Node");
    u8g2.setCursor(10, 28); u8g2.print("Initializing...");
    u8g2.setCursor(10, 42); u8g2.print("EU868  /  TTN");
    u8g2.sendBuffer();

    Serial.println("[Display] OLED initialized.");
}

void updateDisplay(const SensorData& sData,
                   const GpsData&    gData,
                   const LoRaStatus& lStatus,
                   int               mode) {
    u8g2.clearBuffer();
    u8g2.setFont(u8g2_font_6x10_tf);

    const int Y0 = 10;
    const int Y1 = 22;
    const int Y2 = 34;
    const int Y3 = 46;
    const int Y4 = 58;

    switch (mode) {

        case 0:
            u8g2.setCursor(0, Y0); u8g2.print("-- Sensor  [1/3] --");
            if (sData.valid) {
                u8g2.setCursor(0, Y1);
                u8g2.printf("T: %.1f C", sData.temperature);
                u8g2.setCursor(0, Y2);
                u8g2.printf("H: %.1f %%", sData.humidity);
                u8g2.setCursor(0, Y3);
                u8g2.printf("P: %.1f hPa", sData.pressure);
                u8g2.setCursor(0, Y4);
                u8g2.printf("G: %.1f kOhm", sData.gas_resistance / 1000.0f);
            } else {
                u8g2.setCursor(0, Y2); u8g2.print("  Sensor");
                u8g2.setCursor(0, Y3); u8g2.print("Unavailable!");
            }
            break;

        case 1:
            u8g2.setCursor(0, Y0); u8g2.print("--- GPS    [2/3] ---");
            u8g2.setCursor(0, Y1);
            u8g2.printf("Sats:%d  HDOP:%.1f", gData.satellites, gData.hdop);

            if (gData.valid) {
                u8g2.setCursor(0, Y2);
                u8g2.printf("Lat:%.5f", gData.latitude);
                u8g2.setCursor(0, Y3);
                u8g2.printf("Lng:%.5f", gData.longitude);
                u8g2.setCursor(0, Y4);
                u8g2.printf("Alt:%.1fm [FIX]", gData.altitude);
            } else {
                u8g2.setCursor(0, Y2); u8g2.print("No GPS fix");
                u8g2.setCursor(0, Y3); u8g2.print("Searching...");
                u8g2.setCursor(0, Y4); u8g2.print("(Use outdoors)");
            }
            break;

        case 2:
            u8g2.setCursor(0, Y0); u8g2.print("- LoRaWAN [3/3] -");
            u8g2.setCursor(0, Y1);
            u8g2.print(lStatus.joined ? "Status: JOINED" : "Status: OFFLINE");
            u8g2.setCursor(0, Y2);
            u8g2.printf("Pkts:  %d", lStatus.packetCounter);
            u8g2.setCursor(0, Y3);
            if (lStatus.packetCounter == 0) {
                u8g2.print("Last:  --");
            } else {
                u8g2.print(lStatus.lastSendResult == 0 ? "Last:  OK" : "Last:  FAIL");
            }
            u8g2.setCursor(0, Y4);
            u8g2.print("EU868 / TTN");
            break;
    }

    u8g2.sendBuffer();
}