#include "leds.h"

void ledsInit(void)
{
    __HAL_RCC_GPIOB_CLK_ENABLE();  //turn on port B clock
    __HAL_RCC_GPIOC_CLK_ENABLE(); // turn on port C clock
    __HAL_RCC_GPIOD_CLK_ENABLE();  //turn on port D clock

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


    // Buttons PC2, PC5, PC3: 00 input, 01 pull-up
    GPIOC->MODER &= ~(GPIO_MODER_MODE2 | GPIO_MODER_MODE5 | GPIO_MODER_MODE3);
    GPIOC->PUPDR &= ~(GPIO_PUPDR_PUPD2 | GPIO_PUPDR_PUPD5 | GPIO_PUPDR_PUPD3);
    GPIOC->PUPDR |=  (GPIO_PUPDR_PUPD2_0 | GPIO_PUPDR_PUPD5_0 | GPIO_PUPDR_PUPD3_0);

    // Button PB12: 00 input, 01 pull-up
    GPIOB->MODER &= ~GPIO_MODER_MODE12;
    GPIOB->PUPDR &= ~GPIO_PUPDR_PUPD12;
    GPIOB->PUPDR |=  GPIO_PUPDR_PUPD12_0;
}

void Led_Set(GPIO_TypeDef *port, uint16_t pin, int on)
{
    HAL_GPIO_WritePin(port, pin, on ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

void Led_Toggle(GPIO_TypeDef *port, uint16_t pin)
{
    HAL_GPIO_TogglePin(port, pin);
}
static GPIO_TypeDef * const ledPort[NUM_PADS] = { greenLedPort, redLedPort, yellowLedPort, blueLedPort };
static const uint16_t       ledPin[NUM_PADS]  = { greenLedPin,  redLedPin,  yellowLedPin,  blueLedPin  };
static GPIO_TypeDef * const btnPort[NUM_PADS] = { greenBtnPort, redBtnPort, yellowBtnPort, blueBtnPort };
static const uint16_t       btnPin[NUM_PADS]  = { greenBtnPin,  redBtnPin,  yellowBtnPin,  blueBtnPin  };

void ledSet(uint8_t pad, bool on)
{
    Led_Set(ledPort[pad], ledPin[pad], on);
}

void ledsAllOff(void)
{
    for (uint8_t i = 0; i < NUM_PADS; i++) Led_Set(ledPort[i], ledPin[i], 0);
}

uint8_t ledsReadButtons(void)  // pull-up: pressed reads 0, flip to 1
{
    uint8_t pads = 0;
    for (uint8_t i = 0; i < NUM_PADS; i++)
        if (!(btnPort[i]->IDR & btnPin[i])) pads |= (1U << i);
    return pads;
}