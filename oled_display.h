#pragma once
// =============================================================================
// Display driver for the JMD-IPS130-V2.0 (ST7789, 240x240, SPI, no CS pin).
//
// The file keeps its old "oled_" name and API so the rest of the project does
// not change. If your other files use OLED_MODE_* names that are not listed in
// the enum below, add them here.
// =============================================================================

#include <Arduino.h>

enum OledMode : uint8_t {
    OLED_MODE_BOOT,
    OLED_MODE_CONNECTING,
    OLED_MODE_LISTENING,
    OLED_MODE_SPEAKING,
    OLED_MODE_THINKING,
    OLED_MODE_MUSIC,
    OLED_MODE_NEWS,
    OLED_MODE_ERROR
};

/** Initialise SPI and the panel. Returns false only if setup itself failed. */
bool oledBegin();

/** Append a printf-style line to the scrolling log (truncated to 40 chars). */
void oledLog(const char* fmt, ...);

/** Full-screen red error message. */
void oledFatal(const char* fmt, ...);

/** Update the coloured status bar. No-op if the mode did not change. */
void oledSetMode(uint8_t mode);

/** Update the WiFi indicator. No-op if the state did not change. */
void oledSetNet(bool up);
