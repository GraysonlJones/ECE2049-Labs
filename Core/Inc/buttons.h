#ifndef BUTTONS_H          // guard: stops this file being included twice
#define BUTTONS_H

#include "main.h"       // for GPIO_TypeDef, GPIO_PIN_x, HAL functions

#define redButtonPort  GPIOC
#define redButtonPin   GPIO_PIN_2 //! red Button on port C2 IO C | CN7-35

#define greenButtonPort  GPIOC
#define greenButtonPin   GPIO_PIN_5 //* green Button on port 5 IO C | CN10-6


#define yellowButtonPort  GPIOC
#define yellowButtonPin   GPIO_PIN_3 //imp yellow Button on port 3 IO C | CN7-37

#define blueButtonPort  GPIOB
#define blueButtonPin   GPIO_PIN_12 //? blue Button on port 12 IO B | CN10-16

#define buttonSampleMs 20   // debounce: sample the buttons at most every 20 ms

// bit order matches the pad numbers used everywhere else (0 green, 1 red, 2 yellow, 3 blue)
#define btnGreen   (1 << 0)
#define btnRed     (1 << 1)
#define btnYellow  (1 << 2)
#define btnBlue    (1 << 3)

/**
   * @brief  Set up all four Button pins as, inputs with pull up (0=pressed).
   * @note   Call once in main.c, inside USER CODE BEGIN 2, after the MX_..._Init() calls.
   */
void ButtonsInit(void);

/**
   * @brief  Sample the buttons (debounced) and report new presses.
   * @retval Buttons that went down since the last sample, 1 = just pressed. 0 if sampled too recently.
   */
uint8_t buttonsUpdate(void);

/**
   * @brief  Buttons that were held down at the last buttonsUpdate() sample, 1 = pressed.
   * @note   Use for "is it still held?" (lighting a pad while held, waiting for release).
   */
uint8_t buttonsHeld(void);


#endif