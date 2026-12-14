#include "SSGame.h"
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include "leds.h"
#include "buttons.h"
#include "buzzer.h"
#include "Adafruit_ST77xx_Macros.h"
#include "Adafruit_TFTShield18_Macros.h"
#include "Adafruit_ST7735_API.h"

/*
    gameState: what the game is doing right now.

    WELCOME          title screen, waiting for SELECT
    SHOWING_PATTERN  countdown, then flash the pattern back to the player
    AWAITING_INPUT   player repeats the pattern on the pads
    LOGGING          score screen (win or lose)
    GAME_OVER        you lose :( flashy random LEDs for a bit
*/
typedef enum {
    WELCOME,
    SHOWING_PATTERN,
    AWAITING_INPUT,
    LOGGING,
    GAME_OVER //you lose :(
} gameState; //gonna open up the door when the light shines in...

static gameState state;       // current game state
static uint32_t stateStartMs; // time that we entered the state
extern Buzzer buzzer1;
extern RNG_HandleTypeDef hrng;
extern Note const chromaticScale[NUM_NOTES];

#define MAX_LEVEL           32
#define FLASH_MS            600   // how long each LED stays on
#define COUNTDOWN_MS        3000  // 3..2..1 before the first pattern
#define LEAD_IN_MS          1000  // pause before a pattern starts
#define SCORE_SCREEN_MS     5000  // score screen timeout
#define GAME_OVER_MS        3000  // how long the game over flashing lasts
#define GAME_OVER_FLASH_MS  50    // random LED + note period while game over
#define HISTORY_LEN         5     // presses shown in the "LAST 5" HUD
#define DIM_GRAY            0x4208  // pad color when not pressed

static const uint32_t noteIndex[NUM_PADS]   = { 3, 7, 10, 2 };  // C, E, G, B (scale starts at A)
static const uint16_t brightColor[NUM_PADS] = { ST77XX_GREEN, ST77XX_RED, ST77XX_YELLOW, ST77XX_BLUE };
static const uint16_t dimColor[NUM_PADS]    = { DIM_GRAY, DIM_GRAY, DIM_GRAY, DIM_GRAY };

static uint8_t  sequence[MAX_LEVEL];   // the pattern
static uint8_t  history[MAX_LEVEL];    // player presses this round
static uint32_t historyCount, level, inputIndex, score;
static uint32_t lastCount, lastFlash;
static uint8_t  lastPads, litPad;
static bool     ledIsOn, countingDown, lastSelect = true;

static uint8_t randomPad(void)
{
    uint32_t r = 0;
    HAL_RNG_GenerateRandomNumber(&hrng, &r);
    return r % NUM_PADS;
}

static void text(int16_t x, int16_t y, uint8_t size, uint16_t color, const char *s)
{
    Display_setTextSize(size, size);
    Display_setTextColor(color);
    Display_setCursor(x, y);
    Display_print(s);
}

static void message(const char *s, uint16_t color)
{
    Display_fillRect(0, 112, 160, 16, ST77XX_BLACK);
    text(4, 116, 1, color, s);
}

static void padOutput(uint8_t pad, bool on)  // LED + buzzer
{
    ledSet(pad, on);
    if (on) {
        buzzerSetNote(&buzzer1, chromaticScale[noteIndex[pad]], 1);
        buzzerEnable(&buzzer1);
    } else {
        buzzerDisable(&buzzer1);
    }
}

static void padSet(uint8_t pad, bool on)     // LED + buzzer + screen
{
    padOutput(pad, on);
    Display_fillRect(6 + (pad % 2) * 46, 18 + (pad / 2) * 46, 42, 42, on ? brightColor[pad] : dimColor[pad]);
}

static void allOff(void)
{
    ledsAllOff();
    buzzerDisable(&buzzer1);
    ledIsOn = false;
}

static void drawHud(void)  // level + last HISTORY_LEN presses
{
    char buf[12];
    Display_fillRect(102, 32, 56, 16, ST77XX_BLACK);
    snprintf(buf, sizeof(buf), "%lu", (unsigned long)level);
    text(102, 32, 2, ST77XX_WHITE, buf);

    uint32_t start = historyCount > HISTORY_LEN ? historyCount - HISTORY_LEN : 0;
    for (uint32_t k = 0; k < HISTORY_LEN; k++) {
        Display_fillRect(102 + k * 11, 72, 9, 9,
            start + k < historyCount ? brightColor[history[start + k]] : ST77XX_BLACK);
    }
}

static void enterState(gameState next)
{
    state = next;                         // new state = input state (`next`)
    stateStartMs = HAL_GetTick();         // ms since boot, like System.bootTimeInMS  (Im java sytnaxing my way through this okay...)

    switch (state) {
    case WELCOME:
        allOff();
        Display_fillScreen(ST77XX_BLACK);
        text(35, 20, 3, ST77XX_WHITE, "SIMON");
        text(20, 60, 1, ST77XX_WHITE, "Push to start");
        break;

    case SHOWING_PATTERN:
        ledIsOn = false;
        if (countingDown) {
            Display_fillScreen(ST77XX_BLACK);
            lastCount = 0;
        } else {
            drawHud();
            message(level > 1 ? "Correct" : "Watch", ST77XX_WHITE);
        }
        break;

    case AWAITING_INPUT:
        inputIndex = historyCount = lastPads = 0;
        buttonsReset();
        drawHud();
        message("Your turn!", ST77XX_CYAN);
        break;

    case LOGGING: {
        char buf[24];
        allOff();
        Display_fillScreen(ST77XX_BLACK);
        text(10, 30, 3, ST77XX_RED, score >= MAX_LEVEL ? "YOU WIN" : "YOU LOSE");
        snprintf(buf, sizeof(buf), "Score: %lu", (unsigned long)score);
        text(50, 70, 1, ST77XX_WHITE, buf);
        text(20, 95, 1, ST77XX_WHITE, "Push SELECT to reset");
        break;
    }

    case GAME_OVER:
        allOff();
        Display_fillScreen(ST77XX_BLACK);
        text(44, 30, 3, ST77XX_RED, "GAME");
        text(44, 60, 3, ST77XX_RED, "OVER");
        lastFlash = 0xFFFFFFFF;
        break;
    }
}

void gameInit(void)
{
    enterState(WELCOME); //LETS GET IT STARTED IN HERE!!!
}

// 3..2..1, then draw the game screen and restart SHOWING_PATTERN for real
static void updateCountdown(uint32_t elapsed)
{
    if (elapsed >= COUNTDOWN_MS) {
        countingDown = false;
        Display_fillScreen(ST77XX_BLACK);
        text(6, 5, 1, ST77XX_WHITE, "SIMON");
        text(102, 20, 1, ST77XX_WHITE, "LEVEL");
        text(102, 60, 1, ST77XX_WHITE, "LAST 5");
        for (uint8_t i = 0; i < NUM_PADS; i++) {
            padSet(i, false);
        }
        enterState(SHOWING_PATTERN);           // restarts the timer for the pattern
    } else if (COUNTDOWN_MS / 1000 - elapsed / 1000 != lastCount) {
        lastCount = COUNTDOWN_MS / 1000 - elapsed / 1000;
        char buf[2] = { (char)('0' + lastCount), 0 };
        Display_fillRect(64, 44, 32, 40, ST77XX_BLACK);
        text(68, 48, 4, ST77XX_WHITE, buf);
    }
}

// light one LED/tone at a time, using 'elapsed' for timing
static void updateShowing(uint32_t elapsed)
{
    if (elapsed < LEAD_IN_MS) {
        return;
    }

    uint32_t t = elapsed - LEAD_IN_MS;
    uint32_t period = FLASH_MS * 3 / 2;
    uint32_t step = t / period;
    bool on = (t % period) < FLASH_MS;

    if (step >= level) {
        allOff();
        enterState(AWAITING_INPUT);
    } else if (on && !ledIsOn) {
        litPad = sequence[step];
        padSet(litPad, true);
        ledIsOn = true;
    } else if (!on && ledIsOn) {
        padSet(litPad, false);
        ledIsOn = false;
    }
}

// compare each button press to the sequence
// right -> keep going / next round; wrong -> GAME_OVER
static void updateInput(void)
{
    uint8_t newPress = buttonsUpdate();
    uint8_t pads = buttonsHeld();

    for (uint8_t i = 0; i < NUM_PADS; i++) {  // live button display
        if ((pads ^ lastPads) & (1 << i)) {
            padSet(i, pads & (1 << i));
        }
    }
    lastPads = pads;

    if (newPress && inputIndex < level) {              // extra presses after the pattern is done are ignored
        uint8_t pad = 0;
        while (!(newPress & (1 << pad))) {
            pad++;
        }
        history[historyCount++] = pad;
        drawHud();
        if (pad != sequence[inputIndex]) {
            score = level - 1;
            enterState(GAME_OVER);
        } else {
            inputIndex++;
        }
    } else if (pads == 0 && inputIndex >= level) {     // whole pattern right
        if (level >= MAX_LEVEL) {
            score = level;
            enterState(LOGGING);
        } else {
            sequence[level++] = randomPad();
            enterState(SHOWING_PATTERN);
        }
    }
}

void SSUpdate(uint32_t buttons)
{
    uint32_t elapsed = HAL_GetTick() - stateStartMs; // total time elaspsed in the last state; unsigned
    bool selectNow = !(buttons & TFTSHIELD_BUTTON_IN);  // joystick press, active low
    bool selectPressed = selectNow && !lastSelect;
    lastSelect = selectNow;

    if (selectPressed && state != WELCOME && state != LOGGING) {  // SELECT mid-game -> welcome
        countingDown = false;
        enterState(WELCOME);
        return;
    }

    switch (state) {
    case WELCOME:
        // wait for a button press, then build a sequence
        if (selectPressed) {
            level = 1;
            sequence[0] = randomPad();
            countingDown = true;
            enterState(SHOWING_PATTERN);
        }
        break;

    case SHOWING_PATTERN:
        if (countingDown) {
            updateCountdown(elapsed);
        } else {
            updateShowing(elapsed);
        }
        break;

    case AWAITING_INPUT:
        updateInput();
        break;

    case LOGGING:
        if (selectPressed || elapsed >= SCORE_SCREEN_MS) {
            enterState(WELCOME);
        }
        break;

    case GAME_OVER:
        //lose conditions
        if (elapsed >= GAME_OVER_MS) {
            enterState(LOGGING);
        } else if (elapsed / GAME_OVER_FLASH_MS != lastFlash) {  // random LED + note every 50 ms
            lastFlash = elapsed / GAME_OVER_FLASH_MS;
            ledsAllOff();
            padOutput(randomPad(), true);
        }
        break;
    }
//At the edge of madness, in a time of sadness
// An immortal soldier, finds his home
// Proven under fire, over trench and wire
// No fear of death he’s unshakeable
//- Sir Adrian Carton de Wiart
}
