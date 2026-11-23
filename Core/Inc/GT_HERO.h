#ifndef SSGame_H          // guard: stops this file being included twice
#define SSGame_H


#include "main.h"


/**
   * @brief  Set up the Simon Says Game.
   * @note   Call once in main.c
   */
void gameInit(void);

/**
    @brief Update the Simon Says game;
    @param Update SS based one what button was pushed
*/
void SSUpdate(uint32_t buttons);   // call once per main-loop pass
#endif