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

        // ---- settings ----
        #define fallMs       1500   // time for a note to fall from the top to the hit bar
        #define hitWindowMs   150   // press within +/- this many ms of the note's time = hit
        #define gapMs          20   // short silence at the end of each note
        #define maxNotes       32   // array room = player notes in notes.c (raise it if you add notes)
        #define waitY          -1   // drawnY value: not on screen yet
        #define doneY          -2   // drawnY value: already hit or missed

        // ---- per-song state (static = kept between passes) ----
        static uint32_t noteTime[maxNotes + 1];   // ms into the song each note plays (and hits the bar); last entry = song end
        static uint8_t  songIndex[maxNotes];      // where each note sits in notes.c's song
        static int16_t  drawnY[maxNotes];         // row the note is drawn at, or waitY / doneY
        static uint32_t numNotes;                 // player notes in the song
        static uint32_t songStartedAt = 0xFFFFFFFF;

        if (songStartedAt != stateStartMs) {      // first pass of a new game: build the note list
            songStartedAt = stateStartMs;
            // copy the player notes out of the song, skipping background notes.
            // a background note's time goes to the note before it, so the rhythm stays the same.
            uint32_t sum = 0, base = 0;
            numNotes = 0;
            for (uint32_t i = 0; i < songLength(); i++) {
                if (songNoteAt(i)->pad != padNone) {
                    if (numNotes == maxNotes) break;     // arrays full
                    if (numNotes == 0) base = sum;       // song starts at the first player note
                    noteTime[numNotes] = sum - base;
                    songIndex[numNotes] = (uint8_t)i;
                    drawnY[numNotes]    = waitY;
                    numNotes++;
                }
                sum += songNoteAt(i)->durationMs;
            }
            noteTime[numNotes]  = sum - base;          // song end
        }

        // ms into the song; negative for the first fallMs so the first notes can fall in
        int32_t t = (int32_t)elapsed - fallMs;

        // TODO: advance the song -> play each note when its time comes (noteIdx = next note to play)
        while (noteIdx < numNotes && t >= (int32_t)noteTime[noteIdx]) {
            notePlay(0);                                                     // turn the buzzer PWM on...
            TIM1->PSC = HAL_RCC_GetHCLKFreq() /
                        (TIM1->ARR * songNoteAt(songIndex[noteIdx])->hz);    // ...at this note's pitch (same math as buzzerSetNote)
            noteIdx++;
        }
        if (t >= (int32_t)noteTime[noteIdx] - gapMs) noteStop();   // noteTime[noteIdx] = next note (or song end) -> silence just before it

        // TODO: move falling notes -> redraw a note only when its row changes
        for (uint32_t k = 0; k < numNotes; k++) {
            int32_t ahead = (int32_t)noteTime[k] - t;       // ms until it reaches the hit bar
            if (ahead > fallMs) break;                       // not on screen yet, nor anything after it
            if (drawnY[k] == doneY) continue;

            uint8_t pad = songNoteAt(songIndex[k])->pad;
            int16_t y = (int16_t)(hitY - ahead * (hitY - playTop) / fallMs);
            if (y != drawnY[k]) {
                if (drawnY[k] >= 0) screenEraseNote(pad, drawnY[k]);
                screenDrawNote(pad, y);
                drawnY[k] = y;
            }
        }

        // TODO: judge newPress against the note at the hit bar
        //  hit  = closest unfinished note in that lane within +/- hitWindowMs
        //  miss = a note goes past the window with no press (presses with no note nearby are ignored)
        for (uint8_t pad = 0; pad < NUM_PADS; pad++) {
            if (!(newPress & (1 << pad))) continue;
            int32_t best = -1, bestErr = hitWindowMs + 1;
            for (uint32_t k = 0; k < numNotes; k++) {
                int32_t err = (int32_t)noteTime[k] - t;     // + = early, - = late
                if (err > hitWindowMs) break;                // this and later notes are too far away
                if (drawnY[k] == doneY || songNoteAt(songIndex[k])->pad != pad) continue;
                if (err < 0) err = -err;
                if (err <= hitWindowMs && err < bestErr) { best = (int32_t)k; bestErr = err; }
            }
            if (best >= 0) {
                if (drawnY[best] >= 0) screenEraseNote(pad, drawnY[best]);
                drawnY[best] = doneY;
                hits++;
                screenHud(hits, misses, numNotes - hits - misses);
            }
        }
        for (uint32_t k = 0; k < numNotes && t > (int32_t)noteTime[k] + hitWindowMs; k++) {
            if (drawnY[k] != doneY) {
                if (drawnY[k] >= 0) screenEraseNote(songNoteAt(songIndex[k])->pad, drawnY[k]);
                drawnY[k] = doneY;
                misses++;
                screenHud(hits, misses, numNotes - hits - misses);
            }
        }

        // TODO: advance the song

        // TODO: move falling notes

        // TODO: judge newPress against the note at the hit bar 

        // TODO: screenHud and when the counts change

        (void)newPress;

        if (t > (int32_t)noteTime[numNotes] + hitWindowMs) enterState(RESULT);  // song over and every note judged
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
