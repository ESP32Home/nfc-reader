#include <Arduino.h>
#include <U8g2lib.h>
#include <Wire.h>

#include "pn532_hsu_version.h"

namespace {
constexpr uint8_t kSdaPin = 5;
constexpr uint8_t kSclPin = 6;
constexpr uint8_t kOledAddress = 0x3C;
constexpr uint8_t kPn532RxPin = 20;
constexpr uint8_t kPn532TxPin = 21;
constexpr uint32_t kBusClockHz = 100000;
constexpr uint32_t kDisplayPhaseMs = 5000;

// The board's 72 x 40 panel exposes this window of the controller buffer.
constexpr int kPanelX = 30;
constexpr int kPanelY = 12;
constexpr int kPanelWidth = 72;
constexpr int kPanelHeight = 40;

U8G2_SSD1306_128X64_NONAME_F_HW_I2C display(
    U8G2_R0, U8X8_PIN_NONE, kSclPin, kSdaPin);
PN532_HSU reader(Serial1, kPn532RxPin, kPn532TxPin);

uint8_t probeAddress(uint8_t address)
{
    Wire.beginTransmission(address);
    return Wire.endTransmission();
}

void showMessage(const char* message, const uint8_t* font)
{
    display.setFont(font);
    const int x = kPanelX + (kPanelWidth - display.getStrWidth(message)) / 2;
    const int baseline = kPanelY +
        (kPanelHeight + display.getAscent() + display.getDescent()) / 2;
    display.clearBuffer();
    display.drawStr(x, baseline, message);
    display.sendBuffer();
}

void waitForDisplayPhase(uint32_t started)
{
    const uint32_t elapsed = millis() - started;
    if (elapsed < kDisplayPhaseMs) {
        delay(kDisplayPhaseMs - elapsed);
    }
}
}

void setup()
{
    Serial.begin(115200);
    reader.begin();
    display.setI2CAddress(kOledAddress << 1);
    display.setBusClock(kBusClockHz);
    display.begin();
    Wire.setTimeOut(25);
    display.setContrast(255);
}

void loop()
{
    const uint32_t started = millis();
    const uint8_t status = probeAddress(kOledAddress);
    if (status == 0) {
        showMessage("OK", u8g2_font_logisoso24_tf);
        Serial.println("OLED 0x3C: address ACK, check for OK and NFC status every 5 seconds");
    } else {
        Serial.printf("OLED 0x3C: probe failed (Wire status %u)\n", static_cast<unsigned>(status));
    }
    Serial.println("PN532 HSU: sending wakeup and version query (UART1 RX20 TX21, 115200 8N1)");
    const bool nfcResponded = reportPn532Version(reader, Serial);
    waitForDisplayPhase(started);

    const uint32_t statusStarted = millis();
    if (status == 0) {
        showMessage(nfcResponded ? "NFC-YES" : "NFC-NO", u8g2_font_9x15B_tr);
    }
    waitForDisplayPhase(statusStarted);
}
