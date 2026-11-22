#include <Arduino.h>
#include <U8g2lib.h>

namespace {
constexpr uint8_t kSdaPin = 5;
constexpr uint8_t kSclPin = 6;
constexpr uint8_t kOledAddress = 0x3C;
constexpr uint32_t kBusClockHz = 100000;

// The board's 72 x 40 panel exposes this window of the controller buffer.
constexpr int kPanelX = 30;
constexpr int kPanelY = 12;
constexpr int kPanelWidth = 72;
constexpr int kPanelHeight = 40;

U8G2_SSD1306_128X64_NONAME_F_HW_I2C display(
    U8G2_R0, U8X8_PIN_NONE, kSclPin, kSdaPin);
}

void setup()
{
    display.setI2CAddress(kOledAddress << 1);
    display.setBusClock(kBusClockHz);
    display.begin();

    constexpr char message[] = "Hello World";
    display.setFont(u8g2_font_6x10_tr);
    const int x = kPanelX + (kPanelWidth - display.getStrWidth(message)) / 2;
    const int baseline = kPanelY +
        (kPanelHeight + display.getAscent() + display.getDescent()) / 2;

    display.clearBuffer();
    display.drawStr(x, baseline, message);
    display.sendBuffer();
}

void loop()
{
    delay(1000);
}
