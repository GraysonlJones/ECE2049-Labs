#include "screenStuff.h"
#include <stdio.h>
#include <string.h>
#include "Adafruit_ST77xx_Macros.h"
#include "Adafruit_ST7735_API.h"

#define GRAY       0x4208   // forcast hit bar
#define DARK_GRAY  0x18E3   // lane guide line
#define MID_GRAY   0x8410   // HUD labels


static const uint16_t laneColor[NUM_LANES] = { ST77XX_GREEN, ST77XX_RED, ST77XX_YELLOW, ST77XX_BLUE };

static void text(int16_t x, int16_t y, uint8_t size, uint16_t color, const char *s) {
    Display_setTextSize(size, size);
    Display_setTextColor(color);
    Display_setCursor(x, y);
    Display_print(s);
}

// Built-in font is 6 px wide per character at size 1. // this fucntion was written by claude, as I did not want to
// write text multiple times
static void textCentered(int16_t y, uint8_t size, uint16_t color, const char *s) {
    int16_t w = (int16_t)(strlen(s) * 6 * size);
    text((SCREEN_W - w) / 2, y, size, color, s);
}

void screenWelcome(void) {
    Display_fillScreen(ST77XX_BLACK);
    textCentered(26, 3, ST77XX_WHITE, "GT_HERO");
    for (uint8_t i = 0; i < NUM_LANES; i++)
        Display_fillRect(38 + i * 22, 62, 18, 6, laneColor[i]);
    textCentered(84, 1, ST77XX_WHITE, "Press the joystick");
    textCentered(96, 1, ST77XX_WHITE, "to begin");
}

void screenCountdownStart(void) {
    Display_fillScreen(ST77XX_BLACK);
    textCentered(16, 1, ST77XX_WHITE, "GET READY");
}

void screenCountdownNumber(uint8_t n) {
    char buf[2] = { (char)('0' + n), 0 };
    Display_fillRect(60, 40, 40, 48, ST77XX_BLACK);  // erase the old digit
    textCentered(46, 5, ST77XX_WHITE, buf);
}

void screenPlayfield(void) {
    Display_fillScreen(ST77XX_BLACK);
    text(2, 2, 1, ST77XX_WHITE, "GT_HERO");
    for (uint8_t i = 0; i < NUM_LANES; i++) {
        Display_drawFastVLine(LANE_X(i) + LANE_W / 2, PLAY_TOP, PLAY_BOT - PLAY_TOP, DARK_GRAY);
        screenHitBar(i, false);
    }
    Display_drawFastVLine(120, PLAY_TOP, PLAY_BOT - PLAY_TOP, MID_GRAY);
    text(HUD_X, 14, 1, MID_GRAY, "HIT");
    text(HUD_X, 46, 1, MID_GRAY, "MISS");
    text(HUD_X, 78, 1, MID_GRAY, "LEFT");
}

void screenHitBar(uint8_t lane, bool lit) {
    Display_fillRect(LANE_X(lane), HIT_Y - HIT_H / 2, LANE_W, HIT_H, lit ? laneColor[lane] : GRAY);
}

// Clip a note's rows to the play area. Returns false if nothing is visible.
static bool noteRows(int16_t y, int16_t *top, int16_t *h) {
    int16_t t = y - NOTE_H / 2, b = t + NOTE_H;
    if (t < PLAY_TOP) t = PLAY_TOP;
    if (b > PLAY_BOT) b = PLAY_BOT;
    if (b <= t) return false;
    *top = t; *h = b - t;
    return true;
}

void screenDrawNote(uint8_t lane, int16_t y) {
    int16_t top, h;
    if (noteRows(y, &top, &h))
        Display_fillRect(LANE_X(lane), top, LANE_W, h, laneColor[lane]);
}

void screenEraseNote(uint8_t lane, int16_t y) {
    int16_t top, h;
    if (!noteRows(y, &top, &h)) return;
    Display_fillRect(LANE_X(lane), top, LANE_W, h, ST77XX_BLACK);
    Display_drawFastVLine(LANE_X(lane) + LANE_W / 2, top, h, DARK_GRAY);
    if (top < HIT_Y + HIT_H / 2 && top + h > HIT_Y - HIT_H / 2)   // overlapped the hit bar
        screenHitBar(lane, false);
}

void screenHud(uint32_t hits, uint32_t misses, uint32_t left) {
    char buf[6];
    Display_fillRect(HUD_X, 24, SCREEN_W - HUD_X, 16, ST77XX_BLACK);
    Display_fillRect(HUD_X, 56, SCREEN_W - HUD_X, 16, ST77XX_BLACK);
    Display_fillRect(HUD_X, 88, SCREEN_W - HUD_X, 16, ST77XX_BLACK);
    snprintf(buf, sizeof(buf), "%lu", (unsigned long)hits);
    text(HUD_X, 24, 2, ST77XX_GREEN, buf);
    snprintf(buf, sizeof(buf), "%lu", (unsigned long)misses);
    text(HUD_X, 56, 2, ST77XX_RED, buf);
    snprintf(buf, sizeof(buf), "%lu", (unsigned long)left);
    text(HUD_X, 88, 2, ST77XX_WHITE, buf);
}

void screenResult(bool win, uint32_t hits, uint32_t total, uint32_t misses) {
    char buf[24];
    uint32_t pct = total ? (100 * hits) / total : 0;
    Display_fillScreen(ST77XX_BLACK);
    textCentered(18, 2, win ? ST77XX_GREEN : ST77XX_RED, win ? "YOU WIN" : "YOU LOSE");
    snprintf(buf, sizeof(buf), "Score: %lu / %lu", (unsigned long)hits, (unsigned long)total);

    textCentered(52, 1, ST77XX_WHITE, buf);
    snprintf(buf, sizeof(buf), "Accuracy: %lu%%", (unsigned long)pct);

    textCentered(64, 1, ST77XX_WHITE, buf);
    snprintf(buf, sizeof(buf), "Misses: %lu", (unsigned long)misses);

    textCentered(76, 1, MID_GRAY, buf);
    textCentered(104, 1, ST77XX_WHITE, "Push SELECT");

}
