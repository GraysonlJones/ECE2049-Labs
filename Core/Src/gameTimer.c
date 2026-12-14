/**
 * gameTimer.c — Battleship game clock (TIM2, bare-register), based on the
 * ECE2049 Lecture 3.1 stopwatch example
 *
 * Timer clock: 32 MHz (SYSCLK = HSI / 2 = 32 MHz, HCLK = PCLK1 = SYSCLK, so TIM2
 * on APB1 is clocked at 32 MHz).
 *
 *   update rate = 32 MHz / ((PSC + 1) * (ARR + 1))
 *               = 32 MHz / (32 * 1000) = 1 kHz  ->  one interrupt per 1 ms
 *
 * The interrupt only counts gameTicks. The game itself runs in the main loop.
 */
#include "stm32h5xx.h"
#include "gameTimer.h"

#define tickPriority 1

volatile uint32_t gameTicks = 0;      // ms since timer start; ISR writes, main loop reads

void startGameTimer(void) {
    RCC->APB1LENR |= RCC_APB1LENR_TIM2EN;  //  clock on (|= so the other APB1 peripherals stay on)
    TIM2->PSC  = 31;                       //  32 MHz / 32 = 1 MHz 1 us per count
    TIM2->ARR  = 999;                      //  1000 counts = 1 ms 1 kHz interrupts
    TIM2->EGR  = TIM_EGR_UG;               //  load this uppppp
    TIM2->SR   = ~TIM_SR_UIF;              //  clear the flag UG just set
    TIM2->DIER = TIM_DIER_UIE;             //  interrupt on full
    NVIC_SetPriority(TIM2_IRQn, tickPriority);
    NVIC_EnableIRQ(TIM2_IRQn);             //  let TIM2's interrupt through the NVIC
    TIM2->CR1  = TIM_CR1_CEN;              //  send it
}

void TIM2_IRQHandler(void) {               // name must match startup_stm32h533xx.s exactly
    TIM2->SR = ~TIM_SR_UIF;                //  clear flag FIRST or it re-fires forever
    gameTicks++;                           //  tick up
}
