#include <stdbool.h>
#include "stm32h5xx.h"
#include "gameTimer.h"
#include "GT_HERO.h"
#include "Adafruit_TFTShield18_API.h"

// TIM2 counts gameTicks, TIM3 runs the game. DMA/SPI/I2C (priority 0) and TIM2 (riority 1)
// can interrupt TIM3 (priority 6), so transfers finish and no ticks are lost.

#define tickPriority 1
#define stepPriority 6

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

void startGameStepTimer(void) {
    RCC->APB1LENR |= RCC_APB1LENR_TIM3EN;  //  same as TIM2
    TIM3->PSC  = 31;
    TIM3->ARR  = 999;
    TIM3->EGR  = TIM_EGR_UG;
    TIM3->SR   = ~TIM_SR_UIF;
    TIM3->DIER = TIM_DIER_UIE;
    NVIC_SetPriority(TIM3_IRQn, stepPriority);
    NVIC_EnableIRQ(TIM3_IRQn);
    TIM3->CR1  = TIM_CR1_CEN;
}

void TIM2_IRQHandler(void) {               
    TIM2->SR = ~TIM_SR_UIF;                
    gameTicks++;                           
}

void TIM3_IRQHandler(void) {
    TIM3->SR = ~TIM_SR_UIF;
    GT_HERO_Update(TFTShield18_readButtons());
}
