#ifndef LEDS_H          // guard: stops this file being included twice
#define LEDS_H

#include "main.h"       // for GPIO_TypeDef, GPIO_PIN_x, HAL functions
#include <stdbool.h>
#include <stdint.h>

#define NUM_PADS 4      // 0 green, 1 red, 2 yellow, 3 blue

// ---------------- LEDs (GND on CN7-19) ----------------
#define redLedPort     GPIOC
#define redLedPin      GPIO_PIN_10  //! red led    PC10 | CN7-1

#define greenLedPort   GPIOC
#define greenLedPin    GPIO_PIN_11  //* green led  PC11 | CN7-2

#define yellowLedPort  GPIOC
#define yellowLedPin   GPIO_PIN_12  //imp yellow led PC12 | CN7-3

#define blueLedPort    GPIOD
#define blueLedPin     GPIO_PIN_2   //? blue led   PD2  | CN7-4


/**
 * @brief  Set up all four LED pins as outputs, starting LOW (off).
 * @note   Call once in main.c, inside USER CODE BEGIN 2, after the MX_..._Init() calls.
 */
void ledsInit(void);

/**
 * @brief  Turn one LED on or off, think hard wiring on/off.
 * @param  port  GPIO port, e.g. redLedPort
 * @param  pin   GPIO pin mask, e.g. redLedPin
 * @param  on    nonzero = on, 0 = off
 */
void Led_Set(GPIO_TypeDef *port, uint16_t pin, int on);

/**
 * @brief  Turn one LED to its opposite state, think flipping a switch.
 * @param  port  GPIO port, e.g. redLedPort
 * @param  pin   GPIO pin mask, e.g. redLedPin
 */
void Led_Toggle(GPIO_TypeDef *port, uint16_t pin);

/**
 * @brief  Turn an LED on or off by pad number.
 * @param  pad  0 green, 1 red, 2 yellow, 3 blue (no range check)
 * @param  on   true = on, false = off
 */
void ledSet(uint8_t pad, bool on);

/**
 * @brief  Turn all four LEDs off.
 */
void ledsAllOff(void);

#endif /* LEDS_H */
