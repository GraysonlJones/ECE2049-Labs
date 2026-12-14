#ifndef BUZZER_H
#define BUZZER_H

#include <stdint.h>
#include <stdbool.h>
#include "stm32h5xx_hal.h"

/* Note frequencies in Hz, octave 1 (A4 = 440 Hz). Flats are aliases of the sharps. */
#define NOTE_A 440
#define NOTE_A_SHARP 474
#define NOTE_B_FLAT NOTE_A_SHARP
#define NOTE_B 494
#define NOTE_C 523
#define NOTE_C_SHARP 554
#define NOTE_D_FLAT NOTE_C_SHARP
#define NOTE_D 587
#define NOTE_D_SHARP 622
#define NOTE_E_FLAT NOTE_D_SHARP
#define NOTE_E 659
#define NOTE_F 698
#define NOTE_F_SHARP 740
#define NOTE_G_FLAT NOTE_F_SHARP
#define NOTE_G 784
#define NOTE_G_SHARP 831
#define NOTE_A_FLAT NOTE_G_SHARP

/* Raw frequency scaling used by buzzerSetNote */
#define OCTAVE_UP(__NOTE__, __OCTAVE__) ((__NOTE__) * (__OCTAVE__))
#define OCTAVE_DOWN(__NOTE__, __OCTAVE__) ((__NOTE__) / (__OCTAVE__))

#define NUM_NOTES 12

/* A note's frequency in Hz */
typedef uint32_t Note;

/* The 12 notes of one octave, A through G#, in order. Index with 0..NUM_NOTES-1. */
extern Note const chromaticScale[NUM_NOTES];

typedef struct _buzzer {
    TIM_HandleTypeDef *buzzerTimerHandle;
    uint32_t buzzerChannel;
    bool currBuzzerState;
} Buzzer;

/** Starts PWM output on the buzzer's timer channel and records it as on. */
void buzzerEnable(Buzzer * const buzzer);

/** Stops PWM output on the buzzer's timer channel and records it as off. */
void buzzerDisable(Buzzer * const buzzer);

/**
 * Sets the buzzer's pitch by reprogramming its timer prescaler. Does not start or stop output.
 *
 * @param note   Base frequency, usually an entry of chromaticScale
 * @param octave 1 plays the note as given. Values above 1 multiply the frequency by octave
 *               (2 doubles, 3 triples, ...). Values of 0 or less divide it by (2 - octave),
 *               so 0 halves it, -1 divides by 3, and so on.
 */
void buzzerSetNote(Buzzer const *buzzer, Note note, int32_t octave);

/** Returns the timer prescaler value that makes the PWM run at the note's frequency, given the current auto-reload value. */
uint32_t buzzerGetPrescalerFromNote(Buzzer const *buzzer, Note note);

#endif // BUZZER_H
