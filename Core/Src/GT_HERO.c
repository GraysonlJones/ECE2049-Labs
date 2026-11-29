  #include "GT_HERO.h"
  #include "leds.h"
  #include "buttons.h"
  #include "notes.h"
  #include "Adafruit_ST77xx_Macros.h"
  #include "Adafruit_TFTShield18_Macros.h"
  #include "screenStuff.h"
  #include "gameTimer.h"
  /*
    gameState object? (whatever the C eq of an object is ig),

    -----------------------------------,
    Contains:

      WELCOME    - title screen, wait for SELECT on joystick
      COUNTDOWN  - 3, 2, 1... GT HERO!!!
      PLAYING    - song plays, notes fall, buttons get read, rock on...
      RESULT     - you win/lose + score, wait for SELECT on joystick
  */
  typedef enum {
      WELCOME,
      COUNTDOWN,
      PLAYING,
      RESULT
  } gameState; //gonna open up the door when the light shines in...

static gameState state;
static uint32_t stateStartMs; //time that we entered the state

#define countdownMs 3000

static uint32_t hits, misses;   // scoring
static uint32_t noteIdx;        // which note of the song is next
static uint32_t lastCount;      // last countdown digit drawn
static uint8_t lastPads;       // buttons held last pass (for the hit bars)
static bool lastSelect = true;

static void padOutput(uint8_t pad, bool on)  // LED + buzzer
{
    ledSet(pad, on);

    if (on) {
        notePlay(pad);
    }
    else {
        noteStop();
    }
}

static void padSet(uint8_t pad, bool on)     // LED + buzzer + hit bar on screen
{
    padOutput(pad, on);
    screenHitBar(pad, on);
}

static void allOff(void)
{
    ledsAllOff();
    noteStop();
}

static void enterState(gameState next) {
      state = next;                         //new state = input state (`next`)
      stateStartMs = gameTicks;         // ms since boot, like System.bootTimeInMS  (Im java sytnaxing my way through this okay...)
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
          hits = misses = noteIdx = 0;
          lastPads = 0;
          screenPlayfield();
          screenHud(hits, misses, songPlayableCount());
          break;
      case RESULT:
          allOff();
          screenResult(hits * 10 >= songPlayableCount() * 7, hits, songPlayableCount(), misses);  // win at 70%+
          break;
      }
}
// dont go crying to your mama cause you're on your own in the real world

void gameInit(void) {
    enterState(WELCOME); //LETS GET IT STARTED IN HERE!!!
}

void GT_HERO_Update(uint32_t buttons) {

    uint32_t elapsed = gameTicks - stateStartMs; // total time elaspsed in the current state; unsigned
    bool selectNow = !(buttons & TFTSHIELD_BUTTON_IN);  // joystick press, active low
    bool selectPressed = selectNow && !lastSelect;
    lastSelect = selectNow;

    if (selectPressed && state != WELCOME) {  // SELECT anywhere else -> welcome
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
        } else if (3 - elapsed / 1000 != lastCount) {   // only redraw when the digit changes
            lastCount = 3 - elapsed / 1000;
            screenCountdownNumber(lastCount);
        }
        break;

    case PLAYING:
    {
        uint8_t newPress = buttonsUpdate();   // debounced inside buttons.c
        uint8_t pads     = buttonsHeld();

        for (uint8_t i = 0; i < NUM_PADS; i++)  // light hit bar + LED while held
            if ((pads ^ lastPads) & (1 << i)) padSet(i, pads & (1 << i));
        lastPads = pads;

        // TODO: advance the song

        // TODO: move falling notes

        // TODO: judge newPress against the note at the hit bar 

        // TODO: screenHud and when the counts change

        (void)newPress;

        if (noteIdx >= songLength()) enterState(RESULT);
        break;
    }

    case RESULT:
        // SELECT is handled above and goes back to WELCOME
        break;
    }
//At the edge of madness, in a time of sadness
// An immortal soldier, finds his home
// Proven under fire, over trench and wire
// No fear of death he’s unshakeable
//- Sir Adrian Carton de Wiart
}
