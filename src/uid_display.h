#pragma once

#ifdef MANTA_OLED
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
    // Leave a small margin around the manta on the 72 × 40 panel.
    constexpr int outline[][2] = {
        {3, 4}, {20, 12}, {28, 7}, {43, 7}, {51, 12}, {68, 4},
        {63, 16}, {54, 23}, {44, 27}, {36, 28}, {27, 27}, {17, 23},
        {8, 16}, {3, 4}
    };
    for (unsigned i = 1; i < sizeof(outline) / sizeof(outline[0]); ++i) {
        uidDisplay.drawLine(outline[i - 1][0], outline[i - 1][1], outline[i][0], outline[i][1]);
    }
    uidDisplay.drawBox(28, 14, 2, 2);
    uidDisplay.drawBox(42, 14, 2, 2);
    uidDisplay.drawLine(30, 19, 33, 22);
    uidDisplay.drawLine(33, 22, 38, 22);
    uidDisplay.drawLine(38, 22, 41, 19);
    uidDisplay.drawLine(36, 28, 36, 32);
    uidDisplay.drawLine(36, 32, 42, 35);
    uidDisplay.sendBuffer();
}

static void startDisplay()
{
    uidDisplay.begin();
    showScanPrompt();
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
#else
static inline void startDisplay() {}
static inline void showScanPrompt() {}
static inline void showUid(const uint8_t*, uint8_t) {}
#endif
