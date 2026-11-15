#include "leds.h"

void ledsInit(void)
{
    __HAL_RCC_GPIOC_CLK_ENABLE(); // turn on port C clock
    __HAL_RCC_GPIOD_CLK_ENABLE();  //turn on port D clock

    // Set the starting level before configuring the pins avoiding high glitches
    HAL_GPIO_WritePin(redLedPort, redLedPin, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(greenLedPort, greenLedPin, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(yellowLedPort, yellowLedPin, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(blueLedPort, blueLedPin, GPIO_PIN_RESET);

    GPIO_InitTypeDef g = {0};                          // a struct, zero-filled
    g.Pin   = redLedPin | greenLedPin | yellowLedPin;  // bit mask: both pins at once
    g.Mode  = GPIO_MODE_OUTPUT_PP;                     // push-pull output
    g.Pull  = GPIO_NOPULL;
    g.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(GPIOC, &g);                          // &g passes a pointer to g

    GPIO_InitTypeDef d = {0};                          // a struct, zero-filled
    d.Pin   = blueLedPin;                              // bit mask
    d.Mode  = GPIO_MODE_OUTPUT_PP;                     // push-pull output
    d.Pull  = GPIO_NOPULL;
    d.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(GPIOD, &d);  
}

void Led_Set(GPIO_TypeDef *port, uint16_t pin, int on)
{
    HAL_GPIO_WritePin(port, pin, on ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

void Led_Toggle(GPIO_TypeDef *port, uint16_t pin)
{
    HAL_GPIO_TogglePin(port, pin);
}