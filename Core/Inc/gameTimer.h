#ifndef GAMETIMER_H          // guard: stops this file being included twice
#define GAMETIMER_H

#include <stdint.h>

/* ms since startGameTimer(). Written by the TIM2 interrupt, read only everywhere else. */
extern volatile uint32_t gameTicks;

/**
 * @brief  Start TIM2 as the 1 ms game clock.
 * @note   Call once in main.c, inside USER CODE BEGIN 2, after SystemClock_Config().
 */
void startGameTimer(void);

#endif /* GAMETIMER_H */
