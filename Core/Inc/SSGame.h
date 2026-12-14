#ifndef SSGame_H          // guard: stops this file being included twice
#define SSGame_H

#include "main.h"

/**
 * @brief  Set up the Simon Says game.
 * @note   Call once in main.c
 */
void gameInit(void);

/**
 * @brief  Run one pass of the Simon Says state machine.
 * @note   Call once per main-loop pass.
 * @param  buttons  Raw TFT shield button bitmask, active low. Only the joystick
 *                  press (TFTSHIELD_BUTTON_IN) is used, as SELECT. The four
 *                  coloured pads are read separately through buttons.h.
 */
void SSUpdate(uint32_t buttons);

#endif /* SSGame_H */
