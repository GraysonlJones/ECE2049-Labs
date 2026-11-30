#include "GT_HERO.h"
#include "leds.h"
#include "buttons.h"
#include "notes.h"
#include "Adafruit_ST77xx_Macros.h"
#include "Adafruit_TFTShield18_Macros.h"
#include "screenStuff.h"
#include "gameTimer.h"

/*
  gameState object? (whatever the C eq of an object is ig)

  WELCOME   - title screen, wait for SELECT
  COUNTDOWN - 3, 2, 1... GT HERO!!!
  PLAYING   - song plays, notes fall, rock on...
  RESULT    - you win/lose + score, wait for SELECT
*/
typedef enum {
    WELCOME,
    COUNTDOWN,
    PLAYING,
    RESULT
} gameState; //gonna open up the door when the light shines in...

#define countdownMs 3000
#define noteGapMs 15 // silence between notes
#define msPerPixel 10
#define fallMs ((hitY - playTop) * msPerPixel) // top to hit bar
#define frameMs 30
#define maxFalling 8
#define hitWindowMs 80 // +/- ms around the hit bar that counts as a hit

typedef struct {
    bool on;
    bool judged; // already counted as a hit or miss
    uint8_t lane;
    uint32_t dropMs;
    int16_t y;
} fallingNote;

static gameState state;
static uint32_t stateStartMs;
static uint32_t hits, misses;
static uint32_t lastCount;
static uint8_t lastPads;
static bool lastSelect = true;

static uint32_t noteIdx, playMs; // next note to play, and when
static uint32_t dropIdx, dropMs; // next note to drop, and when
static uint32_t lastFrameMs;
static fallingNote falling[maxFalling];

static void padSet(uint8_t pad, bool on) {
    ledSet(pad, on);
    screenHitBar(pad, on);
}

static void allOff(void) {
    ledsAllOff();
    noteStop();
}

static void enterState(gameState next) {
    state = next;
    stateStartMs = gameTicks; // Im java sytnaxing my way through this okay...
    switch (state) {
    case WELCOME:
        allOff();
        screenWelcome();
        break;
    case COUNTDOWN:
        allOff();
        screenCountdownStart();
        lastCount = 0;
        break;
    case PLAYING:
        hits = misses = noteIdx = dropIdx = 0;
        lastPads = 0;
        dropMs = lastFrameMs = gameTicks;
        playMs = gameTicks + fallMs;
        for (int i = 0; i < maxFalling; i++) falling[i].on = false;
        screenPlayfield();
        screenHud(hits, misses, songPlayableCount());
        break;
    case RESULT:
        allOff();
        screenResult(hits * 10 >= songPlayableCount() * 7, hits, songPlayableCount(), misses); // win at 70%+
        break;
    }
}
// dont go crying to your mama cause you're on your own in the real world

void gameInit(void) {
    enterState(WELCOME); //LETS GET IT STARTED IN HERE!!!
}

void GT_HERO_Update(uint32_t buttons) {
    uint32_t elapsed = gameTicks - stateStartMs;
    bool selectNow = !(buttons & TFTSHIELD_BUTTON_IN); // active low
    bool selectPressed = selectNow && !lastSelect;
    lastSelect = selectNow;

    if (selectPressed && state != WELCOME) {
        enterState(WELCOME);
        return;
    }

    switch (state) {
    case WELCOME:
        if (selectPressed) enterState(COUNTDOWN);
        break;

    case COUNTDOWN:
        if (elapsed >= countdownMs) {
            enterState(PLAYING);
        } else if (3 - elapsed / 1000 != lastCount) {
            lastCount = 3 - elapsed / 1000;
            screenCountdownNumber(lastCount);
        }
        break;

    case PLAYING: {
        uint8_t newPress = buttonsUpdate();
        uint8_t pads = buttonsHeld();

        for (uint8_t i = 0; i < NUM_PADS; i++)
            if ((pads ^ lastPads) & (1 << i)) padSet(i, pads & (1 << i));
        lastPads = pads;

        // play
        const songNote *n = songNoteAt(noteIdx);
        if (n && gameTicks >= playMs) {
            playHz(n->hz);
            playMs += n->durationMs;
            noteIdx++;
        } else if (gameTicks >= playMs - noteGapMs) {
            noteStop();
        }

        // drop, fallMs ahead of play
        const songNote *d = songNoteAt(dropIdx);
        if (d && gameTicks >= dropMs) {
            if (d->pad != padNone) {
                for (int i = 0; i < maxFalling; i++) {
                    if (!falling[i].on) {
                        falling[i] = (fallingNote){ true, false, d->pad, dropMs, playTop };
                        break;
                    }
                }
            }
            dropMs += d->durationMs;
            dropIdx++;
        } //nested if statments go brrrrrrr.

        // move
        if (gameTicks - lastFrameMs >= frameMs) {
            lastFrameMs = gameTicks;
            for (int i = 0; i < maxFalling; i++) {
                if (!falling[i].on) continue;
                int16_t y = playTop + (gameTicks - falling[i].dropMs) / msPerPixel;
                if (y == falling[i].y) continue;
                screenEraseNote(falling[i].lane, falling[i].y);
                if (y > playBot + noteH) {
                    falling[i].on = false;
                } else {
                    screenDrawNote(falling[i].lane, y);
                    falling[i].y = y;
                }
            }
        } //if statments are a poor mans ROS

        // doom slayers final judgment (is the note correctly hit?)
        bool scoreChanged = false;
        for (int i = 0; i < maxFalling; i++) {
            if (!falling[i].on || falling[i].judged) continue;
            uint32_t hitMs = falling[i].dropMs + fallMs;

            if ((newPress & (1 << falling[i].lane)) 
            && gameTicks + hitWindowMs >= hitMs 
            && gameTicks <= hitMs + hitWindowMs) {

                hits++;
                newPress &= ~(1 << falling[i].lane); 
                screenEraseNote(falling[i].lane, falling[i].y);
                falling[i].on = false;
                scoreChanged = true;

            } else if (gameTicks > hitMs + hitWindowMs) {
                misses++;
                falling[i].judged = true;
                scoreChanged = true;
            }
        }
        if (scoreChanged) screenHud(hits, misses, songPlayableCount() - hits - misses);

        if (!n && gameTicks >= playMs) enterState(RESULT);
        break;
    }

    case RESULT:
        break;
    }
//At the edge of madness, in a time of sadness
// An immortal soldier, finds his home
// Proven under fire, over trench and wire
// No fear of death he’s unshakeable
//- Sir Adrian Carton de Wiart
}
