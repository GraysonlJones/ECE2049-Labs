#include "leds.h"

// Pad order matches NUM_PADS: 0 green, 1 red, 2 yellow, 3 blue
static GPIO_TypeDef * const ledPort[NUM_PADS] = { greenLedPort, redLedPort, yellowLedPort, blueLedPort };
static const uint16_t       ledPin[NUM_PADS]  = { greenLedPin,  redLedPin,  yellowLedPin,  blueLedPin  };

void ledsInit(void)
{
    __HAL_RCC_GPIOC_CLK_ENABLE();  // turn on port C clock
    __HAL_RCC_GPIOD_CLK_ENABLE();  // turn on port D clock

    // Set the starting level before configuring the pins avoiding high glitches
    HAL_GPIO_WritePin(redLedPort, redLedPin, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(greenLedPort, greenLedPin, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(yellowLedPort, yellowLedPin, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(blueLedPort, blueLedPin, GPIO_PIN_RESET);

    // LEDs PC10, PC11, PC12: 01 output
    GPIOC->MODER &= ~(GPIO_MODER_MODE10 | GPIO_MODER_MODE11 | GPIO_MODER_MODE12);
    GPIOC->MODER |=  (GPIO_MODER_MODE10_0 | GPIO_MODER_MODE11_0 | GPIO_MODER_MODE12_0);

    // LED PD2: 01 output
    GPIOD->MODER &= ~GPIO_MODER_MODE2;
    GPIOD->MODER |=  GPIO_MODER_MODE2_0;
}

void Led_Set(GPIO_TypeDef *port, uint16_t pin, int on)
{
    HAL_GPIO_WritePin(port, pin, on ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

void Led_Toggle(GPIO_TypeDef *port, uint16_t pin)
{
    HAL_GPIO_TogglePin(port, pin);
}

// Set one LED by pad number (0 green, 1 red, 2 yellow, 3 blue)
void ledSet(uint8_t pad, bool on)
{
    Led_Set(ledPort[pad], ledPin[pad], on);
}

// Turn all four LEDs off
void ledsAllOff(void)
{
    for (uint8_t i = 0; i < NUM_PADS; i++) Led_Set(ledPort[i], ledPin[i], 0);
}
