#pragma once

#include <Arduino_GFX_Library.h>

namespace cyberfish::board {

// Values from Waveshare's SD_Video_Prism.ino. Confirm the purchased board revision.
inline constexpr int lcdWidth = 240;
inline constexpr int lcdHeight = 240;
inline constexpr int backlight = 20;
inline constexpr int lcdClock = 40000000;
inline Arduino_ESP32SPI bus(38, 39, 40, 41, GFX_NOT_DEFINED, FSPI);
#ifdef CYBERFISH_PRISM_CANDIDATE
// R1 panel diagnostic: rotation 0 uses controller rows 0-239 on this prism.
inline constexpr uint8_t rotation0RowOffset = 0;
#else
inline constexpr uint8_t rotation0RowOffset = 80;
#endif
inline Arduino_ST7789 panel(&bus, 42, 0, true, lcdWidth, lcdHeight, 0, rotation0RowOffset, 0, 0);

inline void applyPrismPanelSettings() {
    // The Waveshare demo's ST7789 table differs from Arduino_GFX 1.4.9 upstream.
    // Apply its panel register values before turning on the visible backlight.
    bus.beginWrite();
    bus.writeC8D8(ST7789_COLMOD, 0x05); // 16-bit MCU interface
    bus.writeCommand(0xB2); // Porch control
    bus.write(0x1F);
    bus.write(0x1F);
    bus.write(0x00);
    bus.write(0x33);
    bus.write(0x33);
    bus.writeC8D8(0xB7, 0x00); // Gate control
    bus.writeC8D8(0xBB, 0x3F); // VCOM
    bus.writeC8D8(0xC3, 0x0F); // VRH voltage
    bus.writeC8D8(0xC6, 0x13); // Panel frame rate control
    bus.endWrite();
}

inline bool beginPanel() {
    pinMode(backlight, OUTPUT);
    digitalWrite(backlight, LOW);
    if (!panel.begin(lcdClock)) return false;
    applyPrismPanelSettings();
    panel.fillScreen(BLACK);
    digitalWrite(backlight, HIGH);
    return true;
}

} // namespace cyberfish::board
