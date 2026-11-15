// put your screen stuff in here
#ifndef screenStuff_H         // guard: stops this file being included twice
#define screenStuff_H

#include "main.h"

//PLEASE DOC THE STUFF PLZZZZZZZZZZZZZZZZZZZZZZZZZZZZZZZZZZZZZZZZZZZZZZ

//#define screenCOsntantsNStuffHERE

/**
   * @brief  Set up all four LED pins as outputs, starting LOW (off).
   * @note   Call once in main.c, inside USER CODE BEGIN 2, after the MX_..._Init() calls.
   */
void screenInit(void); //init screen stuff
/**
   * @brief  Set up all four LED pins as outputs, starting LOW (off).
   * @note   Call once in main.c, inside USER CODE BEGIN 2, after the MX_..._Init() calls.
   */
void screenClear(void);
/**
   * @brief  Set up all four LED pins as outputs, starting LOW (off).
   * @note   Call once in main.c, inside USER CODE BEGIN 2, after the MX_..._Init() calls.
   */
void setStartScreen(void);
/**
   * @brief  Set up all four LED pins as outputs, starting LOW (off).
   * @note   Call once in main.c, inside USER CODE BEGIN 2, after the MX_..._Init() calls.
   */
void setShowScreen(void);
/**
   * @brief  Set up all four LED pins as outputs, starting LOW (off).
   * @note   Call once in main.c, inside USER CODE BEGIN 2, after the MX_..._Init() calls.
   */
void setReadScreen(void);
/**
   * @brief  Set up all four LED pins as outputs, starting LOW (off).
   * @note   Call once in main.c, inside USER CODE BEGIN 2, after the MX_..._Init() calls.
   */
void setSucsessScreen(void);
/**
   * @brief  Set up all four LED pins as outputs, starting LOW (off).
   * @note   Call once in main.c, inside USER CODE BEGIN 2, after the MX_..._Init() calls.
   */
void setFailScreen(void);
/**
   * @brief  Set up all four LED pins as outputs, starting LOW (off).
   * @note   Call once in main.c, inside USER CODE BEGIN 2, after the MX_..._Init() calls.
   */
void setLogScreen(void); 

//Imperial force defied, facing 500 Samurai
//Surrounded and outnumbered, 60 to 1 the sword face the gun
//Bushido dignified, it’s the last stand of the Samurai
//Surrounded and outnumbered
// - Satsuma Rebellion
