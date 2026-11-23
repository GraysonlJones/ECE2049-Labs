/**
 * stopwatch.c — ECE2049 Lecture 3.1 stop watch example (TIM2, bare-register)
 *
 * Timer clock: 32 MHz (default clocks: SYSCLK = HCLK = PCLK1 = 32 MHz, so TIM2
 * on APB1 is clocked at 32 MHz).
 *
 *   update rate = 32 MHz / ((PSC + 1) * (ARR + 1))
 *               = 32 MHz / (32 * 10000) = 100 Hz  ->  one interrupt per 0.01 s
 */
#include <stdio.h>

#include "stm32h5xx.h"
#include "gameTimer.h"
#include "Adafruit_ST7735_API.h"
#include "Adafruit_ST7735_Macros.h"

volatile uint32_t gameTicks = 0;      // ms since timer start; ISR writes, 
  main loop reads

  void startGameTimer(void) {
      RCC->APB1LENR |= RCC_APB1LENR_TIM2EN;  // 1. clock on 
      TIM2->PSC  = 31;                       // 2. 32 MHz / 32 = 1 MHz  -> 1 us per count
      TIM2->ARR  = 999;                      //    1000 counts = 1 ms   -> 1 kHz interrupts
      TIM2->EGR  = TIM_EGR_UG;               //    load this uppppp
      TIM2->SR   = ~TIM_SR_UIF;              //    clear the flag
      TIM2->DIER = TIM_DIER_UIE;             // 3.interrupt on full
      NVIC_EnableIRQ(TIM2_IRQn);                 
      TIM2->CR1  = TIM_CR1_CEN;              // send it
  }

  void TIM2_IRQHandler(void) {
      TIM2->SR = ~TIM_SR_UIF;                // clear flag
      gameTicks++;                           // that's it, keep it tiny
  }

