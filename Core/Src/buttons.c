// #include "buttons.h"

// void ButtonsInit(void)
// {
//     __HAL_RCC_GPIOC_CLK_ENABLE();   // port C clock
//     __HAL_RCC_GPIOB_CLK_ENABLE();   // port B clock

//     GPIO_InitTypeDef g = {0};
//     g.Mode = GPIO_MODE_INPUT;       // MODER = 00: read the pin
//     g.Pull = GPIO_PULLUP;           // PUPDR = 01: reads 1 when released, 0 when pressed

//     g.Pin = redButtonPin | greenButtonPin | yellowButtonPin;   // PC2, PC5, PC3
//     HAL_GPIO_Init(GPIOC, &g);

//     g.Pin = blueButtonPin;                                     // PB12
//     HAL_GPIO_Init(GPIOB, &g);
// }

// uint8_t buttonsUpdate(void) //returns unisgned 8bit int
// {
//     static uint32_t lastSampleMs = 0;   
//     static uint8_t  lastState    = 0;   // which buttons were down at the last sample

//     if (HAL_GetTick() - lastSampleMs < BUTTON_SAMPLE_MS) {
//         return 0;                       // too soon: report nothing new
//     }
//     lastSampleMs = HAL_GetTick();

//     uint8_t now = 0;                    // 1 = pressed (pins read 0 when pressed)
//     if (HAL_GPIO_ReadPin(redButtonPort,    redButtonPin)    == GPIO_PIN_RESET) now |= btnRed;
//     if (HAL_GPIO_ReadPin(greenButtonPort,  greenButtonPin)  == GPIO_PIN_RESET) now |= btnGreen;
//     if (HAL_GPIO_ReadPin(yellowButtonPort, yellowButtonPin) == GPIO_PIN_RESET) now |= btnYellow;
//     if (HAL_GPIO_ReadPin(blueButtonPort,   blueButtonPin)   == GPIO_PIN_RESET) now |= btnBlue;

//     uint8_t justPressed = now & ~lastState;   // down now AND up last time
//     lastState = now;
//     return justPressed;
// }