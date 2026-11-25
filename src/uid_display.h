#pragma once

#include <U8g2lib.h>

// Software I2C keeps the PN532 hardware controller on GPIO0/GPIO1.
static U8G2_SSD1306_72X40_ER_F_SW_I2C uidDisplay(U8G2_R0, 6, 5, U8X8_PIN_NONE);

static void drawDisplayRow(int row, const char* text, bool large)
{
    const int width = uidDisplay.getDisplayWidth();
    const int height = uidDisplay.getDisplayHeight() / 2;
    uidDisplay.setFont(large ? u8g2_font_helvB18_tr : u8g2_font_7x13_tf);
    if (large && (uidDisplay.getStrWidth(text) > width - 2 || uidDisplay.getAscent() > height - 2)) {
        uidDisplay.setFont(u8g2_font_helvB14_tr);
    }
    const int x = (width - uidDisplay.getStrWidth(text)) / 2;
    const int baseline = row * height + (height + uidDisplay.getAscent()) / 2;
    uidDisplay.drawStr(x, baseline, text);
}

static void showScanPrompt()
{
    uidDisplay.clearBuffer();
    drawDisplayRow(0, "SCAN", true);
    drawDisplayRow(1, "TAG", true);
    uidDisplay.sendBuffer();
}

static void showUid(const uint8_t* uid, uint8_t length)
{
    constexpr char hex[] = "0123456789ABCDEF";
    const int bytesPerRow = (length + 1) / 2;
    uidDisplay.clearBuffer();
    for (int row = 0; row < 2; ++row) {
        char line[11] = {};
        int pos = 0;
        for (int i = row * bytesPerRow; i < length && i < (row + 1) * bytesPerRow; ++i) {
            line[pos++] = hex[uid[i] >> 4];
            line[pos++] = hex[uid[i] & 15];
        }
        drawDisplayRow(row, line, length == 4);
    }
    uidDisplay.sendBuffer();
}
