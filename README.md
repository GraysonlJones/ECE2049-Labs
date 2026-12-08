The files and branches contained within this repository are Labs that were completed for the ECE 2049 (Embedded Systems) course at WPI during B term of 2026. This work was done on a [STM32 Nucleo-64 development board with STM32H533RE MCU] (https://www.st.com/en/evaluation-tools/nucleo-h533re.html) and an Adafruit screen (more info below).

# Projects

Each Game has its own branch.

SimonSays - Its Simon Says but on an STM32 and controlled by external buttons, theoretically the game should run forever or until you get 30 points (i cant remember).

GT_HERO - A really bad rhythm game that utilizes external inputs to control the game, it only plays the first 30 notes of the doom theme, so have fun ig.

Battleship - Its Battleship, but on TWO STM32's! Two dev boards run the same program and communicate with each other over Uart to play battle ship featuring custom-ish Art work.

Writeups and Wiring Diagrams are floating around somewhere in the ether of file management and may be added at some point.



# WPI ECE 2049 Starter Code

This repository contains the STM32 starter code project for use in the ECE 2049 lab assignments. The starter code integrates the [Adafruit GFX](https://github.com/adafruit/Adafruit-GFX-Library) and the [Adafruit ST7735](https://github.com/adafruit/Adafruit-ST7735-Library) libraries which have been ported specifically for the WPI ECE 2049 course. This library is not original to this course, rather it is an adaptation of the official libraries as they are written and published online. These libraries are not official releases nor are they maintained by Adafruit and/or its partners. The WPI ECE department manages the release and updates to this port. The Adafruit GFX library is distributed with the BSD license while the Adafruit ST7735 library is distributed with the MIT license, both of which allow redistribution of their code within projects given the original copyright notice is included. As such, the original BSD license for the Adafruit GFX library is included in the [LICENSE](LICENSE) file while the original MIT license for the Adafruit ST7735 library is included in the [LICENSE_MIT](LICENSE_MIT) file.

## Getting Started

This starter code should contain everything that you need to get started on any one of the lab assignments for this course. It already has the graphics library set up and configured so that you can immediately begin calling graphics commands. 

It also includes a hardware-based true random number generator for use with random conditions in the labs. This random number generator generates 32-bit random integers between 0 and the 32-bit integer limit (4,294,967,295). It can be called using the function call shown in the example below, where `hrng` is the struct containing the information about the peripheral that is already defined and `randNum` is the variable used to store the random number:

```
uint32_t randNum;

HAL_RNG_GenerateRandomNumber(&hrng, &randNum);
```

## API Reference

The API reference manual for display functions can be found at this link: https://wpi-ece2049-reimagined-mqp.github.io/ECE2049-STM32-Adafruit-Graphics-Library/files.html, which is updated with every update to the graphics library repository. Two different systems, and therefore APIs, are described in this documentation. Graphics functions are described in the Adafruit_ST7735_API.h file while button and backlight functions are described in the Adafruit_TFTShield18_API.h file.


All licensees are retained by their owners.
