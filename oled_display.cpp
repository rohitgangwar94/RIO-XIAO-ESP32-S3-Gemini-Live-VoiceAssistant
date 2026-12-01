#include "oled_display.h"
#include "config.h"

#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7789.h>
#include <stdarg.h>
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

#define SCR_W        240
#define SCR_H        240
#define HEADER_H     28
#define LINE_H       8                                // text size 1 = 6x8 px
#define LOG_COLS     40
#define LOG_ROWS     ((SCR_H - HEADER_H) / LINE_H)    // 26

static SPIClass        sSpi(HSPI);
static Adafruit_ST7789 sTft(&sSpi, -1, TFT_DC_PIN, TFT_RST_PIN);   // no CS pin
static SemaphoreHandle_t sMtx = NULL;

static bool    sOk    = false;
static uint8_t sMode  = OLED_MODE_BOOT;
static bool    sNetUp = false;

static char    sLines[LOG_ROWS][LOG_COLS + 1];
static uint8_t sCount = 0;     // lines currently stored
static uint8_t sHead  = 0;     // index of the oldest line

static const char* modeName(uint8_t m) {
    switch (m) {
        case OLED_MODE_BOOT:       return "BOOT";
        case OLED_MODE_CONNECTING: return "CONNECTING";
        case OLED_MODE_LISTENING:  return "LISTENING";
        case OLED_MODE_SPEAKING:   return "SPEAKING";
        case OLED_MODE_THINKING:   return "THINKING";
        case OLED_MODE_MUSIC:      return "MUSIC";
        case OLED_MODE_NEWS:       return "NEWS";
        default:                   return "ERROR";
    }
}

static uint16_t modeColor(uint8_t m) {
    switch (m) {
        case OLED_MODE_LISTENING:  return ST77XX_GREEN;
        case OLED_MODE_SPEAKING:   return ST77XX_CYAN;
        case OLED_MODE_THINKING:   return ST77XX_YELLOW;
        case OLED_MODE_MUSIC:      return ST77XX_MAGENTA;
        case OLED_MODE_NEWS:       return ST77XX_ORANGE;
        case OLED_MODE_CONNECTING: return ST77XX_BLUE;
        case OLED_MODE_BOOT:       return ST77XX_WHITE;
        default:                   return ST77XX_RED;
    }
}

// Caller holds sMtx.
static void drawHeader() {
    const uint16_t c = modeColor(sMode);
    sTft.fillRect(0, 0, SCR_W, HEADER_H, c);
    sTft.setTextColor(ST77XX_BLACK, c);
    sTft.setTextSize(2);
    sTft.setCursor(6, 6);
    sTft.print(modeName(sMode));
    sTft.setTextSize(1);
    sTft.setCursor(SCR_W - 6 * 7 - 6, 10);
    sTft.print(sNetUp ? "  WiFi" : "NO WIFI");
}

// Caller holds sMtx.
static void drawLog() {
    sTft.setTextSize(1);
    sTft.setTextColor(ST77XX_WHITE, ST77XX_BLACK);    // opaque: no clear needed
    char row[LOG_COLS + 1];
    for (uint8_t i = 0; i < LOG_ROWS; i++) {
        if (i < sCount) {
            snprintf(row, sizeof(row), "%-*s", LOG_COLS,
                     sLines[(sHead + i) % LOG_ROWS]);
        } else {
            memset(row, ' ', LOG_COLS);
            row[LOG_COLS] = 0;
        }
        sTft.setCursor(0, HEADER_H + 2 + i * LINE_H);
        sTft.print(row);
    }
}

bool oledBegin() {
    sMtx = xSemaphoreCreateMutex();
    if (sMtx == NULL) {
        return false;
    }

    // SCK=9, MISO unused, MOSI=8, no hardware CS. This must come before init():
    // Adafruit's own SPI begin() is then a no-op and keeps these pins.
    sSpi.begin(TFT_SCLK_PIN, -1, TFT_MOSI_PIN, -1);

    // 240x240 panel without a CS line => SPI mode 2 (try SPI_MODE3 if blank).
    sTft.init(SCR_W, SCR_H, SPI_MODE2);
    sTft.setSPISpeed(40000000);
    sTft.setRotation(0);
    sTft.fillScreen(ST77XX_BLACK);
    sTft.setTextWrap(false);

    sOk = true;
    xSemaphoreTake(sMtx, portMAX_DELAY);
    drawHeader();
    xSemaphoreGive(sMtx);
    return true;    // the ST7789 has no readback, so presence cannot be detected
}

void oledLog(const char* fmt, ...) {
    if (!sOk) return;

    char line[LOG_COLS + 1];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(line, sizeof(line), fmt, ap);
    va_end(ap);

    xSemaphoreTake(sMtx, portMAX_DELAY);
    if (sCount < LOG_ROWS) {
        strcpy(sLines[(sHead + sCount) % LOG_ROWS], line);
        sCount++;
    } else {
        strcpy(sLines[sHead], line);
        sHead = (sHead + 1) % LOG_ROWS;
    }
    drawLog();
    xSemaphoreGive(sMtx);
}

void oledSetMode(uint8_t mode) {
    if (!sOk || mode == sMode) return;
    xSemaphoreTake(sMtx, portMAX_DELAY);
    sMode = mode;
    drawHeader();
    xSemaphoreGive(sMtx);
}

void oledSetNet(bool up) {
    if (!sOk || up == sNetUp) return;
    xSemaphoreTake(sMtx, portMAX_DELAY);
    sNetUp = up;
    drawHeader();
    xSemaphoreGive(sMtx);
}

void oledFatal(const char* fmt, ...) {
    if (!sOk) return;

    char msg[96];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(msg, sizeof(msg), fmt, ap);
    va_end(ap);

    xSemaphoreTake(sMtx, portMAX_DELAY);
    sTft.fillScreen(ST77XX_RED);
    sTft.setTextColor(ST77XX_WHITE, ST77XX_RED);
    sTft.setTextWrap(true);
    sTft.setTextSize(2);
    sTft.setCursor(4, 10);
    sTft.print(msg);
    sTft.setTextWrap(false);
    xSemaphoreGive(sMtx);
}
