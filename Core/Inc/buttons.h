#ifndef BUTTONS_H          // guard: stops this file being included twice
#define BUTTONS_H

#include "main.h"       // for GPIO_TypeDef, GPIO_PIN_x, HAL functions
#include <stdint.h>

// ---------------- Buttons (other leg to GND, CN7-19) ----------------
#define redButtonPort     GPIOC
#define redButtonPin      GPIO_PIN_2   //! red button    PC2  | CN7-35

#define greenButtonPort   GPIOC
#define greenButtonPin    GPIO_PIN_5   //* green button  PC5  | CN10-6

#define yellowButtonPort  GPIOC
#define yellowButtonPin   GPIO_PIN_3   //imp yellow button PC3 | CN7-37

#define blueButtonPort    GPIOB
#define blueButtonPin     GPIO_PIN_12  //? blue button   PB12 | CN10-16

#define BUTTON_SAMPLE_MS  20           // debounce: time between samples

// Bit order matches the pad numbers in leds.h (0 green, 1 red, 2 yellow, 3 blue)
#define btnGreen   (1 << 0)
#define btnRed     (1 << 1)
#define btnYellow  (1 << 2)
#define btnBlue    (1 << 3)

/**
 * @brief  Set up all four button pins as inputs with pull-up (0 = pressed).
 * @note   Call once in main.c, inside USER CODE BEGIN 2, after the MX_..._Init() calls.
 */
void ButtonsInit(void);

/**
 * @brief  Forget what was held, so a button that is already down counts as a new press.
 * @note   Call when the player's turn starts.
 */
void buttonsReset(void);

/**
 * @brief  Sample the buttons, at most once every BUTTON_SAMPLE_MS. Call as often as you like.
 * @return Bitmask of buttons that just went down (btnGreen...), 0 if nothing new.
 */
uint8_t buttonsUpdate(void);

/**
 * @brief  Buttons that were down at the last sample.
 * @return Bitmask, 1 = held (btnGreen...).
 */
uint8_t buttonsHeld(void);

#endif /* BUTTONS_H */
