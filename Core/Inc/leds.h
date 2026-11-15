#ifndef LEDS_H          // guard: stops this file being included twice
#define LEDS_H

#include "main.h"       // for GPIO_TypeDef, GPIO_PIN_x, HAL functions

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

#endif