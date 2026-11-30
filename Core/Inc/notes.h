// Song data + note pitches for GT_HERO
#ifndef NOTES_H          // guard: stops this file being included twice
#define NOTES_H

#include "main.h"
#include <stdbool.h>

/*
  a single note of the song including which button it belongs to and how long it lasts
*/
#define padNone 0xFF   // background note: buzzer plays it, nothing falls, nothing to hit

typedef struct {
    uint8_t  pad;          // 0 - green, 1 - red, 2 - yellow, 3 - blue, padNone = background
    uint16_t hz;           // pitch to play on the buzzer
    uint16_t durationMs;   // how long until the next note, kinda like the tempo
} songNote;

/**
   * Number of notes in the song.
   */
uint32_t songLength(void);

/**
   * Get one note of the song.
   * @param  i   note number
   * @return Pointer to the note, or NULL if i is past the end
   */
const songNote * songNoteAt(uint32_t i);

/**
   * Number of notes the player has to hit (skips padNone notes). Use this for scoring.
   */
uint32_t songPlayableCount(void);

/**
   * @brief  Start the buzzer on a pad's pitch (green A#, red C, yellow D, blue E)
   * @param  pad  0-3
   */
void notePlay(uint8_t pad);

/**
   * @brief  Silence the buzzer
   */
void noteStop(void);

/**
   * @brief  Start the buzzer on any frequency (used to play the song).
   * @param  hz  frequency in Hz
   */
void playHz(uint16_t hz);

#endif
