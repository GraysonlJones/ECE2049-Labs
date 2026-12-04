#include "link_test.h"
#include <stdbool.h>
#include "gameTimer.h"
#include "Adafruit_TFTShield18_API.h"
#include "Adafruit_TFTShield18_Macros.h"
#include "Adafruit_ST77xx_Macros.h"
#include "Adafruit_ST7735_API.h"

UART_HandleTypeDef huart1;

static uint8_t rxByte;                  // the RX interrupt drops each byte here
static volatile uint8_t gotByte = 0;    // set in the interrupt, read in the loop

void linkInit(void)
{
    __HAL_RCC_USART1_CLK_ENABLE();
    __HAL_RCC_GPIOB_CLK_ENABLE();

    // PB14 = TX, PB15 = RX, alternate function 4 (USART1)
    GPIO_InitTypeDef g = {0};
    g.Pin       = GPIO_PIN_14 | GPIO_PIN_15;
    g.Mode      = GPIO_MODE_AF_PP;
    g.Pull      = GPIO_PULLUP;
    g.Alternate = GPIO_AF4_USART1;
    HAL_GPIO_Init(GPIOB, &g);

    // Every other setting left at 0 = 8 data bits, no parity, 1 stop bit
    huart1.Instance       = USART1;
    huart1.Init.BaudRate  = LINK_BAUD;
    huart1.Init.Mode      = UART_MODE_TX_RX;
    if (HAL_UART_Init(&huart1) != HAL_OK) {
        Error_Handler();
    }

    HAL_NVIC_EnableIRQ(USART1_IRQn);
    HAL_UART_Receive_IT(&huart1, &rxByte, 1);   // wait for the first byte
}

void USART1_IRQHandler(void)
{
    HAL_UART_IRQHandler(&huart1);
}

void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
    if (huart->Instance == USART1) {
        gotByte = 1;
        HAL_UART_Receive_IT(&huart1, &rxByte, 1);   // wait for the next byte
    }
}

// A noise or overrun error stops receiving, so start it again
void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart)
{
    if (huart->Instance == USART1) {
        HAL_UART_Receive_IT(&huart1, &rxByte, 1);
    }
}

// True once per joystick press (not while held). Reads the shield over I2C every 20 ms.
static bool joystickPressed(void)
{
    static uint32_t lastReadMs = 0;
    static bool wasDown = false;

    if (gameTicks - lastReadMs < 20) return false;
    lastReadMs = gameTicks;

    bool down = !(TFTShield18_readButtons() & TFTSHIELD_BUTTON_IN);   // active low
    bool justPressed = down && !wasDown;
    wasDown = down;
    return justPressed;
}

void linkTestRun(void)
{
    bool green = false;   // screen starts red

    linkInit();

    while (1) {
        if (joystickPressed()) {
            uint8_t ping = 0x55;
            HAL_UART_Transmit(&huart1, &ping, 1, 10);
        }

        if (gotByte) {                          // the other board sent something: swap colors
            gotByte = 0;
            green = !green;
            Display_fillScreen(green ? ST77XX_GREEN : ST77XX_RED);
        }
    }
}
