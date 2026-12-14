#include "GT_HERO.h"
#include <stdbool.h>
#include <stdint.h>
#include "leds.h"
#include "buttons.h"
#include "notes.h"
#include "screenStuff.h"
#include "gameTimer.h"
#include "Adafruit_TFTShield18_Macros.h"

/*
    gameState object? (whatever the C eq of an object is ig)
    What the game is doing right now:

    WELCOME    title screen, wait for SELECT on joystick
    COUNTDOWN  3, 2, 1... GT HERO!!!
    PLAYING    song plays, notes fall, buttons get read, rock on...
    RESULT     you win/lose + score, wait for SELECT on joystick
*/
typedef enum {
    WELCOME,
    COUNTDOWN,
    PLAYING,
    RESULT
} gameState; //gonna open up the door when the light shines in...

// ---- settings ----
#define countdownMs  3000   // 3..2..1 before the song
#define fallMs       1500   // time for a note to fall from the top to the hit bar
#define hitWindowMs   150   // press within +/- this many ms of the note's time = hit
#define gapMs          20   // short silence at the end of each note
#define maxNotes       32   // array room = player notes in notes.c (raise it if you add notes)

// drawnY values for notes that are not on screen
#define waitY          -1   // has not started falling yet
#define doneY          -2   // already hit or missed

static gameState state;
static uint32_t stateStartMs;   // time that we entered the state
static uint32_t lastCount;      // last countdown digit drawn
static uint8_t  lastPads;       // buttons held last pass (for the hit bars)
static bool     lastSelect = true;

// ---- per-song state, rebuilt by buildNoteList() ----
static uint32_t hits, misses;             // scoring
static uint32_t noteIdx;                  // which note of the song plays next
static uint32_t numNotes;                 // player notes in the song
static uint32_t noteTime[maxNotes + 1];   // ms into the song each note plays (and hits the bar); last entry = song end
static uint8_t  songIndex[maxNotes];      // where each note sits in notes.c's song
static int16_t  drawnY[maxNotes];         // row the note is drawn at, or waitY / doneY

static void padSet(uint8_t pad, bool on)  // LED + buzzer + hit bar on screen
{
    ledSet(pad, on);
    if (on) notePlay(pad);
    else    noteStop();
    screenHitBar(pad, on);
}

static void allOff(void)
{
    ledsAllOff();
    noteStop();
}

// Copy the player notes out of the song, skipping background notes.
// A background note's time goes to the note before it, so the rhythm stays the same.
static void buildNoteList(void)
{
    uint32_t sum = 0, base = 0;

    hits = misses = noteIdx = numNotes = 0;
    for (uint32_t i = 0; i < songLength(); i++) {
        const songNote *note = songNoteAt(i);
        if (note->pad != padNone) {
            if (numNotes == maxNotes) break;     // arrays full
            if (numNotes == 0) base = sum;       // song starts at the first player note
            noteTime[numNotes]  = sum - base;
            songIndex[numNotes] = (uint8_t)i;
            drawnY[numNotes]    = waitY;
            numNotes++;
        }
        sum += note->durationMs;
    }
    noteTime[numNotes] = sum - base;             // song end
}

static const songNote *playerNote(uint32_t k)    // k = 0..numNotes-1
{
    return songNoteAt(songIndex[k]);
}

// Take a note out of play (hit or missed) and wipe it off the screen.
static void finishNote(uint32_t k)
{
    if (drawnY[k] >= 0) screenEraseNote(playerNote(k)->pad, drawnY[k]);
    drawnY[k] = doneY;
}

static void enterState(gameState next)
{
    state = next;               // new state = input state (`next`)
    stateStartMs = gameTicks;   // ms since boot, like System.bootTimeInMS  (Im java sytnaxing my way through this okay...)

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
        lastPads = 0;
        buildNoteList();
        screenPlayfield();
        screenHud(hits, misses, numNotes);
        break;

    case RESULT:
        allOff();
        screenResult(hits * 10 >= numNotes * 7, hits, numNotes, misses);  // win at 70%+
        break;
    }
}
// dont go crying to your mama cause you're on your own in the real world

// Light the hit bar + LED (and beep) while a button is held.
static void updatePads(uint8_t pads)
{
    for (uint8_t i = 0; i < NUM_PADS; i++)
        if ((pads ^ lastPads) & (1 << i)) padSet(i, pads & (1 << i));
    lastPads = pads;
}

// Play each note when its time comes, with a short silence before the next one.
static void advanceSong(int32_t t)
{
    while (noteIdx < numNotes && t >= (int32_t)noteTime[noteIdx]) {
        notePlayHz(playerNote(noteIdx)->hz);
        noteIdx++;
    }
    if (t >= (int32_t)noteTime[noteIdx] - gapMs) noteStop();   // noteTime[noteIdx] = next note (or song end)
}

// Move the falling notes, redrawing a note only when its row changes.
static void moveNotes(int32_t t)
{
    for (uint32_t k = 0; k < numNotes; k++) {
        int32_t ahead = (int32_t)noteTime[k] - t;   // ms until it reaches the hit bar
        if (ahead > fallMs) break;                  // not on screen yet, nor anything after it
        if (drawnY[k] == doneY) continue;

        uint8_t pad = playerNote(k)->pad;
        int16_t y = (int16_t)(hitY - ahead * (hitY - playTop) / fallMs);
        if (y != drawnY[k]) {
            if (drawnY[k] >= 0) screenEraseNote(pad, drawnY[k]);
            screenDrawNote(pad, y);
            drawnY[k] = y;
        }
    }
}

// Hit = closest unfinished note in that lane within +/- hitWindowMs.
// Presses with no note nearby are ignored.
static void judgePresses(uint8_t newPress, int32_t t)
{
    for (uint8_t pad = 0; pad < NUM_PADS; pad++) {
        if (!(newPress & (1 << pad))) continue;

        int32_t best = -1, bestErr = hitWindowMs + 1;
        for (uint32_t k = 0; k < numNotes; k++) {
            int32_t err = (int32_t)noteTime[k] - t;   // + = early, - = late
            if (err > hitWindowMs) break;             // this and later notes are too far away
            if (drawnY[k] == doneY || playerNote(k)->pad != pad) continue;
            if (err < 0) err = -err;
            if (err < bestErr) { best = (int32_t)k; bestErr = err; }
        }
        if (best >= 0) {
            finishNote((uint32_t)best);
            hits++;
            screenHud(hits, misses, numNotes - hits - misses);
        }
    }
}

// Miss = a note goes past the hit window with no press.
static void missLateNotes(int32_t t)
{
    for (uint32_t k = 0; k < numNotes && t > (int32_t)noteTime[k] + hitWindowMs; k++) {
        if (drawnY[k] == doneY) continue;
        finishNote(k);
        misses++;
        screenHud(hits, misses, numNotes - hits - misses);
    }
}

void gameInit(void)
{
    enterState(WELCOME); //LETS GET IT STARTED IN HERE!!!
}

void GT_HERO_Update(uint32_t buttons)
{
    uint32_t elapsed = gameTicks - stateStartMs;        // ms spent in the current state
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

    case PLAYING: {
        // ms into the song; negative for the first fallMs so the first notes can fall in
        int32_t t = (int32_t)elapsed - fallMs;
        uint8_t newPress = buttonsUpdate();   // debounced inside buttons.c

        updatePads(buttonsHeld());
        advanceSong(t);
        moveNotes(t);
        judgePresses(newPress, t);
        missLateNotes(t);

        if (t > (int32_t)noteTime[numNotes] + hitWindowMs) enterState(RESULT);  // song over and every note judged
        break;
    }

    case RESULT:
        // SELECT is handled above and goes back to WELCOME
        break;
    }
}

//At the edge of madness, in a time of sadness
// An immortal soldier, finds his home
// Proven under fire, over trench and wire
// No fear of death he’s unshakeable
//- Sir Adrian Carton de Wiart
