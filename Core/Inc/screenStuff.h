// GT_HERO screen drawing. Layout matches the GT_HERO prototype page (160 x 128, rotation 1).
#ifndef screenStuff_H         // guard: stops this file being included twice
#define screenStuff_H

#include "main.h"
#include <stdbool.h>

// ---- screen layout (pixels) ----
#define SCREEN_W     160
#define SCREEN_H     128
#define NUM_LANES    4
#define LANE_X(i)    (2 + 29 * (i))   // left edge of lane i
#define LANE_W       27
#define PLAY_TOP     12               // first row notes can be drawn on
#define PLAY_BOT     118              // one past the last row notes can be drawn on
#define HIT_Y        108              // center row of the hit bar
#define HIT_H        8
#define NOTE_H       6
#define HUD_X        124

/**
   * @brief  Welcome screen: "GT_HERO", lane colors, "Press the joystick to begin".
   * @note   Draw once when entering the welcome state.
   */
void screenWelcome(void);

/**
   * @brief  Clear the screen and draw the "GET READY" heading for the countdown.
   * @note   Draw once when entering the countdown, then call screenCountdownNumber().
   */
void screenCountdownStart(void);

/**
   * @brief  Draw one countdown digit (3, 2, 1), erasing the previous digit.
   * @param  n  Digit to show.
   */
void screenCountdownNumber(uint8_t n);

/**
   * @brief  Draw the empty game board: header, lane guides, dim hit bars, HUD labels.
   * @note   Draw once when the song starts; notes and numbers are drawn on top after.
   */
void screenPlayfield(void);

/**
   * @brief  Light or dim the hit bar at the bottom of a lane.
   * @param  lane  0-3
   * @param  lit   true = lane color (button held / hit), false = gray
   */
void screenHitBar(uint8_t lane, bool lit);

/**
   * @brief  Draw a note block centered on row y in a lane, clipped to the play area.
   * @param  lane  0-3
   * @param  y     center row of the note
   */
void screenDrawNote(uint8_t lane, int16_t y);

/**
   * @brief  Erase a note block drawn with screenDrawNote(), restoring the lane guide
   *         and the hit bar if the note was over it.
   * @param  lane  0-3
   * @param  y     center row the note was drawn at
   */
void screenEraseNote(uint8_t lane, int16_t y);

/**
   * @brief  Redraw the HIT / MISS / LEFT numbers on the right side.
   */
void screenHud(uint32_t hits, uint32_t misses, uint32_t left);

/**
   * @brief  Result screen: "YOU WIN" or "YOU LOSE", score, accuracy, misses, "Push SELECT".
   * @param  win     true for the win screen
   * @param  hits    notes hit
   * @param  total   notes in the song
   * @param  misses  notes missed
   */
void screenResult(bool win, uint32_t hits, uint32_t total, uint32_t misses);

#endif

//Imperial force defied, facing 500 Samurai
//Surrounded and outnumbered, 60 to 1 the sword face the gun
//Bushido dignified, it’s the last stand of the Samurai
//Surrounded and outnumbered
// - Satsuma Rebellion
