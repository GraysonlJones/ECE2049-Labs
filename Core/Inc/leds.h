#ifndef LEDS_H          // guard: stops this file being included twice
#define LEDS_H

#include "main.h"       // for GPIO_TypeDef, GPIO_PIN_x, HAL functions
#include <stdbool.h>

#define NUM_PADS 4   // 0 green, 1 red, 2 yellow, 3 blue

#define redBtnPort     GPIOC
#define redBtnPin      GPIO_PIN_6  // red button PC6 | CN10-4
#define greenBtnPort   GPIOC
#define greenBtnPin    GPIO_PIN_8  // green button PC8 | CN10-2
#define yellowBtnPort  GPIOC
#define yellowBtnPin   GPIO_PIN_4  // yellow button PC4 | CN10-34
#define blueBtnPort    GPIOC
#define blueBtnPin     GPIO_PIN_5  // blue button PC5 | CN10-6
#define redLedPort  GPIOC
#define redLedPin   GPIO_PIN_10 //! red led on port 10 IO C | CN7-1 

#define greenLedPort  GPIOC
#define greenLedPin   GPIO_PIN_11 //* green led on port 11 IO C | CN7-2


#define yellowLedPort  GPIOC
#define yellowLedPin   GPIO_PIN_12 //imp yellow led on port 12 IO C | CN7-3

#define blueLedPort  GPIOD
#define blueLedPin   GPIO_PIN_2 //? blue led on port 2 IO D | CN7-4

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
void Led_Set(GPIO_TypeDef *port, uint16_t pin, int on); // use to set status of pin to ON (1) or off (0)
/**
   * @brief  Turn one LED to its opposite state, think flipping a switch.
   * @param  port  GPIO port, e.g. redLedPort
   * @param  pin   GPIO pin mask, e.g. redLedPin
   * 
   */
void Led_Toggle(GPIO_TypeDef *port, uint16_t pin);


void ledSet(uint8_t pad, bool on);  // LED by pad number
void ledsAllOff(void);
uint8_t ledsReadButtons(void);      // 1 = pressed, bit0 green ... bit3 blue

#endif