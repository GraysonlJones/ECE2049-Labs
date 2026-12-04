#ifndef LINK_TEST_H
#define LINK_TEST_H

#include "main.h"

// Board-to-board link: USART1 on the morpho header
//   PB14 = USART1_TX - wire to the OTHER board's PB15
//   PB15 = USART1_RX - wire from the OTHER board's PB14
//   GND - GND (required)
#define LINK_BAUD 115200

extern UART_HandleTypeDef huart1;

/**
   * @brief  Set up USART1 on PB14/PB15, 115200 8N1, with the RX interrupt enabled.
   */
void linkInit(void);

/**
   * @brief  One-byte wiring test. Never returns. Call after the screen is set up.
   *         Press the joystick in: sends one byte to the other board.
   *         Receive a byte: this board's screen swaps red <-> green.
   */
void linkTestRun(void);

#endif
