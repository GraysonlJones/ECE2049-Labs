#ifndef GT_HERO_H          // guard: stops this file being included twice
#define GT_HERO_H

#include <stdint.h>

/**
 * @brief  Set up the GT_HERO game and show the welcome screen.
 * @note   Call once in main.c, after the display and startGameTimer() are set up.
 */
void gameInit(void);

/**
 * @brief  Run one pass of the GT_HERO state machine.
 * @note   Call once per main-loop pass.
 * @param  buttons  Raw TFT shield button bitmask, active low. Only the joystick
 *                  press (TFTSHIELD_BUTTON_IN) is used, as SELECT. The four
 *                  coloured buttons are read separately through buttons.h.
 */
void GT_HERO_Update(uint32_t buttons);

#endif /* GT_HERO_H */
