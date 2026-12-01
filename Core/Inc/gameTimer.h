
#ifndef GAMETIMER_H
#define GAMETIMER_H

#include <stdint.h>


extern volatile uint32_t gameTicks;


void startGameTimer(void);

void startGameStepTimer(void);

#endif /* GAMETIMER_H */
