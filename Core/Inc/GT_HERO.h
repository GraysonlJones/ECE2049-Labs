#ifndef GT_HERO_H          // guard: stops this file being included twice
#define GT_HERO_H


#include "main.h"


/**
   * @brief  Set up the GT_HERO game.
   * @note   Call once in main.c
   */
void gameInit(void);

/**
    @brief Update the GT_HERO game;
    @param Update GT_HERO based on what button was pushed
*/
void GT_HERO_Update(uint32_t buttons);   // call once per main-loop pass
#endif