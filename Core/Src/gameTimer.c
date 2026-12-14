#include <stdbool.h>
#include "stm32h5xx.h"
#include "gameTimer.h"
#include "Adafruit_TFTShield18_API.h"

// TIM2 counts gameTicks (1 per ms). The game itself runs in the main loop.

#define tickPriority 1

volatile uint32_t gameTicks = 0;      // ms since timer start

void startGameTimer(void) {
    RCC->APB1LENR |= RCC_APB1LENR_TIM2EN;  //  clock on (|= so the other APB1 peripherals stay on)
    TIM2->PSC  = 31;                       //  32 MHz / 32 = 1 MHz 1 us per count
    TIM2->ARR  = 999;                      //  1000 counts = 1 ms 1 kHz interrupts
    TIM2->EGR  = TIM_EGR_UG;               //  load this uppppp
    TIM2->SR   = ~TIM_SR_UIF;              //  clear the flag UG just set
    TIM2->DIER = TIM_DIER_UIE;             //  interrupt on full
    NVIC_SetPriority(TIM2_IRQn, tickPriority);
    NVIC_EnableIRQ(TIM2_IRQn); //  let TIM2's interrupt through the NVIC
    TIM2->CR1  = TIM_CR1_CEN;              //  send it
}

void TIM2_IRQHandler(void) {               
    TIM2->SR = ~TIM_SR_UIF;                
    gameTicks++;                           
}
