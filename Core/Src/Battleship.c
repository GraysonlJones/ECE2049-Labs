#include "Battleship.h"
#include "screensGen.h"
#include <stdlib.h>
#include "gameTimer.h"
#include "buttons.h"
#include "Adafruit_ST77xx_Macros.h"
#include "Adafruit_ST7735_API.h"
#include "Adafruit_TFTShield18_API.h"
#include "Adafruit_TFTShield18_Macros.h"

/*
  Two-board Battleships. Both boards run this same file and talk over UART.

  Screen updates are TODOs, except ships, which are drawn as white cubes.
  useAnimations picks between the animated and plain version of each screen:

      if (useAnimations) {
          // TODO: animations
      } else {
          // TODO: plain screen
      }
*/
static bool useAnimations = true;


/* ========================================================================== */
/*  UART link to the other board: USART1, 115200 8N1                          */
/*    PB14 = TX = Arduino D1 (CN9 pin 2), PB15 = RX = Arduino D0 (CN9 pin 1)   */
/*    wire TX -> other board's RX, RX <- other board's TX, and GND to GND     */
/*  Every message is 3 bytes: { type, row, col }                              */
/* ========================================================================== */

#define LINK_BAUD       115200
#define MSG_QUEUE_SIZE  4

UART_HandleTypeDef huart1;                         // USART1: PB14 (D1) = TX, PB15 (D0) = RX
static uint8_t rxBuffer[3];                        // the message being received on PB15 (RX)

// received messages wait here until bsUpdate() handles them
static uint8_t msgQueue[MSG_QUEUE_SIZE][3];
static volatile uint8_t queueHead = 0;             // the interrupt adds messages here
static volatile uint8_t queueTail = 0;             // the main loop takes messages from here

static void linkInit(void)
{
    __HAL_RCC_USART1_CLK_ENABLE();
    __HAL_RCC_GPIOB_CLK_ENABLE();

    // PB14 = TX, PB15 = RX, alternate function 4 (USART1)
    GPIO_InitTypeDef g = {0};
    g.Pin       = GPIO_PIN_14 | GPIO_PIN_15;
    g.Mode      = GPIO_MODE_AF_PP;
    g.Pull      = GPIO_PULLUP;
    g.Alternate = GPIO_AF4_USART1;
    HAL_GPIO_Init(GPIOB, &g);

    huart1.Instance      = USART1;
    huart1.Init.BaudRate = LINK_BAUD;              // everything else 0 = 8N1
    huart1.Init.Mode     = UART_MODE_TX_RX;
    if (HAL_UART_Init(&huart1) != HAL_OK) Error_Handler();

    HAL_NVIC_EnableIRQ(USART1_IRQn);
    HAL_UART_Receive_IT(&huart1, rxBuffer, 3);     // interrupt when 3 bytes arrive
}

static void linkSend(msgType type, uint8_t row, uint8_t col)
{
    uint8_t message[3] = { (uint8_t)type, row, col };
    HAL_UART_Transmit(&huart1, message, 3, 10);
}

void USART1_IRQHandler(void)
{
    HAL_UART_IRQHandler(&huart1);
}

void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
    if (huart->Instance == USART1) {
        // a full message arrived: add it to the queue, bsUpdate() handles it later
        uint8_t nextHead = (queueHead + 1) % MSG_QUEUE_SIZE;
        if (nextHead != queueTail) {               // dropped only if the queue is full
            msgQueue[queueHead][0] = rxBuffer[0];
            msgQueue[queueHead][1] = rxBuffer[1];
            msgQueue[queueHead][2] = rxBuffer[2];
            queueHead = nextHead;
        }
        HAL_UART_Receive_IT(&huart1, rxBuffer, 3); // wait for the next one
    }
}

void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart)   // an error stops receiving, so start it again
{
    if (huart->Instance == USART1) HAL_UART_Receive_IT(&huart1, rxBuffer, 3);
}


/* ========================================================================== */
/*  game data                                                                 */
/* ========================================================================== */

enum { EMPTY = 0, SHIP, HIT, MISS };               // what's in a grid square

static uint8_t myGrid[GRID_SIZE][GRID_SIZE];       // my ships + where they shot me
static uint8_t shotGrid[GRID_SIZE][GRID_SIZE];     // where I shot them (never has SHIP)
static uint8_t shipIdGrid[GRID_SIZE][GRID_SIZE];   // which of my ships is on a square: 0 = none, 1-5 = shipNum + 1

static const uint8_t shipLength[NUM_SHIPS] = {5, 4, 3, 3, 2};   // placed in this order: carrier, battleship, cruiser, cruiser, destroyer

static gameState state;

// START: who goes first
static bool   iPressedStart, theyPressedStart;     // both players have to press the joystick
static int8_t myRoll, theirRoll;                   // 0-3, -1 = not rolled yet
static bool   iGoFirst;

// SETUP
static uint8_t shipNum;                            // ship being placed: 0-5 = length 5, 4, 3, 3, 2
static bool    shipHorizontal;                     // true = goes right, false = goes down

// cursor from the pots (prev = where it was last loop, so the screen only updates when it moves)
static uint8_t cursorRow, cursorCol;               // row: y pot on PA1 (A1), col: x pot on PA0 (A0)
static uint8_t prevCursorRow, prevCursorCol;
static bool    prevShipHorizontal;

// turns
static uint32_t turnStartMs;                       // gameTicks when YOUR_TURN started
static uint32_t lastSecondsShown;                  // countdown number on screen
static uint8_t  lastShotRow, lastShotCol;          // square of the last shot (mine or theirs)
static bool     lastShotHit;
static bool     lastShotSunk;                      // that hit sank a ship (plays the sink animation)
static bool     waitingForReply;                   // I fired, waiting for hit / miss
static bool     iWon;

// 2 s hit / miss result after every shot (both boards show it at the same time)
static bool     showingResult;
static uint32_t resultStartMs;
static bool     myTurnAfterResult;                 // true: I was shot at, my turn is next
static screenAnim_t resultAnim;                    // explosion / splash / sink over the shot square

// average time to lock a shot
static uint32_t totalLockMs, shotCount;
static uint8_t  avgLockTenths;                     // in 0.1 s, e.g. 34 = 3.4 s


/* ========================================================================== */
/*  pots (cursor)                                                             */
/*    x pot (column) wiper -> A0 = PA0 = ADC_CHANNEL_0 (CN8 pin 1)            */
/*    y pot (row)    wiper -> A1 = PA1 = ADC_CHANNEL_1 (CN8 pin 2)            */
/*    other two legs of each pot -> 3V3 and GND (CN6 pins 4 and 6)            */
/*  One ADC reads both pots, readPot() switches the channel before reading    */
/* ========================================================================== */

ADC_HandleTypeDef hadc1;                           // ADC1: PA0 (A0, x pot), PA1 (A1, y pot)

static void potsInit(void)
{
    // clocks, PA0 and PA1 in analog mode
    __HAL_RCC_ADC_CLK_ENABLE();
    __HAL_RCC_GPIOA_CLK_ENABLE();

    GPIO_InitTypeDef g = {0};
    g.Pin  = GPIO_PIN_0 | GPIO_PIN_1;
    g.Mode = GPIO_MODE_ANALOG;
    g.Pull = GPIO_NOPULL;
    HAL_GPIO_Init(GPIOA, &g);

    // ADC settings
    hadc1.Instance = ADC1;
    hadc1.Init = (ADC_InitTypeDef) {
        .ClockPrescaler  = ADC_CLOCK_SYNC_PCLK_DIV1,   // 32 MHz
        .Resolution      = ADC_RESOLUTION_12B,         // 0-4095
        .ScanConvMode    = ADC_SCAN_DISABLE,           // one channel at a time
        .EOCSelection    = ADC_EOC_SINGLE_CONV,
        .NbrOfConversion = 1,
    };

    // write settings, power up
    if (HAL_ADC_Init(&hadc1) != HAL_OK) Error_Handler();

    // calibrate
    HAL_ADCEx_Calibration_Start(&hadc1, ADC_SINGLE_ENDED);
}

static uint16_t readPot(uint32_t channel)          // ADC_CHANNEL_0 = PA0, ADC_CHANNEL_1 = PA1, returns 0-4095
{
    ADC_ChannelConfTypeDef channelConf = {
        .Channel      = channel,
        .Rank         = ADC_REGULAR_RANK_1,
        .SamplingTime = ADC_SAMPLETIME_47CYCLES_5, // long sample time, pots are high resistance
        .SingleDiff   = ADC_SINGLE_ENDED,
        .OffsetNumber = ADC_OFFSET_NONE,
    };
    HAL_ADC_ConfigChannel(&hadc1, &channelConf);

    HAL_ADC_Start(&hadc1);
    HAL_ADC_PollForConversion(&hadc1, 10);
    return (uint16_t)HAL_ADC_GetValue(&hadc1);
}

static void readCursor(void)                       // 0-4095 -> square 0-9
{
    cursorCol = (uint8_t)((uint32_t)readPot(ADC_CHANNEL_0) * GRID_SIZE / 4096);   // x pot, PA0 (A0)
    cursorRow = (uint8_t)((uint32_t)readPot(ADC_CHANNEL_1) * GRID_SIZE / 4096);   // y pot, PA1 (A1)
}


/* ========================================================================== */
/*  drawing ships: each ship square is its own white cube                     */
/* ========================================================================== */

// Must match the "Board grid" in the screen editor: 10 x 10 cells of 11 px, top left at (9, 17).
// Grid lines are at GRID_X + 11 * k, so the inside of a cell is 10 x 10 px.
#define SQUARE_PX  11                              // grid line to grid line
#define GRID_X     9                               // top left grid line on the screen
#define GRID_Y     17
#define GRID_COLOR 0x3B76                           // "Board grid" colour in the editor

// top left pixel inside a cell: pass these as x, y to screenExplosion / screenSplash overlays
#define CELL_X(col)  (GRID_X + (col) * SQUARE_PX + 1)
#define CELL_Y(row)  (GRID_Y + (row) * SQUARE_PX + 1)

static void drawGridSquare(uint8_t row, uint8_t col, uint16_t color)
{
    // 8 x 8 cube centred in the 10 x 10 cell, so the squares of a ship look like separate cubes
    Display_fillRect(CELL_X(col) + 1, CELL_Y(row) + 1, SQUARE_PX - 3, SQUARE_PX - 3, color);
}

static void drawShip(uint8_t row, uint8_t col, uint8_t length, bool horizontal)
{
    for (uint8_t i = 0; i < length; i++) {
        if (horizontal) drawGridSquare(row, col + i, ST77XX_WHITE);
        else            drawGridSquare(row + i, col, ST77XX_WHITE);
    }
}


// True once per joystick press (not while held). Reads the TFT shield over I2C every 20 ms.
static bool joystickPressed(void)
{
    static uint32_t lastReadMs = 0;
    static bool wasDown = false;

    if (gameTicks - lastReadMs < 20) return false;
    lastReadMs = gameTicks;

    bool down = !(TFTShield18_readButtons() & TFTSHIELD_BUTTON_IN);   // active low
    bool justPressed = down && !wasDown;
    wasDown = down;
    return justPressed;
}


/* ========================================================================== */
/*  game logic helpers                                                        */
/* ========================================================================== */

// is the whole ship on the grid and not on top of another ship?
static bool shipFits(uint8_t row, uint8_t col, uint8_t length, bool horizontal)
{
    for (uint8_t i = 0; i < length; i++) {
        uint8_t squareRow = horizontal ? row     : row + i;
        uint8_t squareCol = horizontal ? col + i : col;
        if (squareRow >= GRID_SIZE || squareCol >= GRID_SIZE) return false;
        if (myGrid[squareRow][squareCol] != EMPTY) return false;
    }
    return true;
}

static void placeShip(uint8_t row, uint8_t col, uint8_t length, bool horizontal, uint8_t id)
{
    for (uint8_t i = 0; i < length; i++) {
        uint8_t r = horizontal ? row     : row + i;
        uint8_t c = horizontal ? col + i : col;
        myGrid[r][c]     = SHIP;
        shipIdGrid[r][c] = id;
    }
}

static bool shipSunk(uint8_t id)                   // every square of ship id has been hit?
{
    for (int row = 0; row < GRID_SIZE; row++)
        for (int col = 0; col < GRID_SIZE; col++)
            if (shipIdGrid[row][col] == id && myGrid[row][col] == SHIP) return false;
    return true;
}

static bool shipsLeft(void)                        // any ship square not hit yet?
{
    for (int row = 0; row < GRID_SIZE; row++)
        for (int col = 0; col < GRID_SIZE; col++)
            if (myGrid[row][col] == SHIP) return true;
    return false;
}

// show hit / miss at lastShotRow, lastShotCol for 2 s
static void startResult(bool myTurnNext)
{
    showingResult     = true;
    resultStartMs     = gameTicks;
    myTurnAfterResult = myTurnNext;

    if (useAnimations) {
        // all three finish inside FLASH_MS (sink 1.7 s, splash 1.6 s, explosion 1.1 s)
        const screenAnimDef_t *anim = lastShotSunk ? &screenSinkAnim
                                    : lastShotHit  ? &screenExplosionAnim
                                    :                &screenSplashAnim;
        screenAnimStart(&resultAnim, anim, CELL_X(lastShotCol), CELL_Y(lastShotRow));
    } else {
        // TODO: draw lastShotRow, lastShotCol red if lastShotHit, yellow if not
    }
}

// the sink sprite is 16 px wide, 3 px past each side of the cell, and its erases paint water
// over the grid lines on both sides of the cell: put them back
static void redrawSinkGridLines(uint8_t row, uint8_t col)
{
    Display_drawFastVLine(CELL_X(col) - 1,         CELL_Y(row), SQUARE_PX - 1, GRID_COLOR);
    Display_drawFastVLine(CELL_X(col) + SQUARE_PX - 1, CELL_Y(row), SQUARE_PX - 1, GRID_COLOR);
}

static void roll(void)                             // my roll for who goes first, sent to the other board
{
    myRoll = (int8_t)(rand() % 4);                 // 0-3
    linkSend(MSG_ROLL, (uint8_t)myRoll, 0);
}


/* ========================================================================== */
/*  state machine                                                             */
/* ========================================================================== */

// runs once when a state starts
static void enterState(gameState next)
{
    state = next;

    switch (state) {
    case START:
        for (int row = 0; row < GRID_SIZE; row++)
            for (int col = 0; col < GRID_SIZE; col++)
                myGrid[row][col] = shotGrid[row][col] = shipIdGrid[row][col] = EMPTY;
        iPressedStart = false;                     // theyPressedStart is cleared at END_GAME, so an early press isn't lost
        myRoll = theirRoll = -1;
        totalLockMs = shotCount = 0;

        if (useAnimations) {
            // TODO: animations
        } else {
            // TODO: title screen, "Press the joystick"
        }
        break;

    case SETUP:
        shipNum = 0;                               // first ship is the 5 long carrier
        shipHorizontal = true;
        prevCursorRow = prevCursorCol = 255;       // forces the first preview to be drawn
        if (useAnimations) {
            // TODO: animations
        } else {
            // TODO: draw the empty grid, "PLACE SHIPS"
        }
        break;

    case YOUR_TURN:
        turnStartMs = gameTicks;
        lastSecondsShown = 0;
        prevCursorRow = prevCursorCol = 255;       // forces the cursor to be drawn
        if (useAnimations) {
            // TODO: animations
        } else {
            // TODO: draw shotGrid (HIT red, MISS yellow), "YOUR TURN"
        }
        break;

    case OPPONENT_TURN:
        if (!waitingForReply) {                    // after firing, stay on the shot grid for the result
            if (useAnimations) {
                // TODO: animations
            } else {
                // TODO: draw myGrid (SHIP with drawShip, HIT red, MISS yellow), "THEIR TURN"
            }
        }
        break;

    case END_GAME:
        theyPressedStart = false;
        avgLockTenths = shotCount ? totalLockMs / shotCount / 100 : 0;
        if (useAnimations) {
            // TODO: animations
        } else {
            // TODO: "YOU WIN" or "YOU LOSE" (use iWon)
        }
        // TODO: show "avgLockTenths/10 . avgLockTenths%10 s/shot" and "Press lock to replay"
        break;
    }
}

// some messages have to wait: nothing while the 2 s result is up, and no shots until my ships are placed
static bool canHandle(uint8_t type)
{
    if (showingResult) return false;
    if (state == SETUP && (type == MSG_SHOT || type == MSG_TIMEOUT)) return false;
    return true;
}

// a message came in from the other board
static void handleMessage(uint8_t type, uint8_t row, uint8_t col)
{
    switch (type) {
    case MSG_PRESSED:                              // they pressed start
        theyPressedStart = true;
        break;

    case MSG_ROLL:                                 // their roll for who goes first (sent in row)
        if (state == START) theirRoll = (int8_t)row;
        break;

    case MSG_SHOT:                                 // they fired at me: check my grid, answer, check ships left
        if (state != OPPONENT_TURN || waitingForReply) break;
        lastShotRow = row;
        lastShotCol = col;
        lastShotHit  = (myGrid[row][col] == SHIP || myGrid[row][col] == HIT);   // an old hit counts as a hit again
        lastShotSunk = false;
        if (lastShotHit) {
            bool newHit = (myGrid[row][col] == SHIP);
            myGrid[row][col] = HIT;
            lastShotSunk = newHit && shipSunk(shipIdGrid[row][col]);   // only the hit that finishes a ship sinks it
            if (!shipsLeft()) {                    // that was my last ship
                linkSend(MSG_LOST, 0, 0);
                iWon = false;
                enterState(END_GAME);
                break;
            }
            linkSend(lastShotSunk ? MSG_SUNK : MSG_HIT, row, col);
        } else {
            myGrid[row][col] = MISS;
            linkSend(MSG_MISS, row, col);
        }
        startResult(true);                         // show it on my grid, then it's my turn
        break;

    case MSG_HIT:                                  // answer to my shot
    case MSG_SUNK:
    case MSG_MISS:
        if (state != OPPONENT_TURN || !waitingForReply) break;
        waitingForReply = false;
        lastShotHit  = (type != MSG_MISS);
        lastShotSunk = (type == MSG_SUNK);
        shotGrid[lastShotRow][lastShotCol] = lastShotHit ? HIT : MISS;
        startResult(false);                        // show it on my shot grid, then wait for their shot
        break;

    case MSG_LOST:                                 // my shot sank their last ship
        if (state != OPPONENT_TURN || !waitingForReply) break;
        waitingForReply = false;
        shotGrid[lastShotRow][lastShotCol] = HIT;
        iWon = true;
        enterState(END_GAME);
        break;

    case MSG_TIMEOUT:                              // they ran out of time
        if (state == OPPONENT_TURN && !waitingForReply) enterState(YOUR_TURN);
        break;
    }
}

void bsInit(void)
{
    linkInit();
    potsInit();
    theyPressedStart = false;
    enterState(START);
}

// runs over and over from the main loop
void bsUpdate(void)
{
    uint8_t newPresses = buttonsUpdate();
    bool lockPressed   = newPresses & btnBlue;     // blue button, PB12 (CN10 pin 16): lock a ship / lock a shot / replay
    bool startPressed  = (state == START) && joystickPressed();   // joystick in: start (only read in START, it's an I2C read)
    bool rotatePressed = newPresses & btnYellow;   // yellow button, PC3 (CN7 pin 37): flip the ship in SETUP

    // handle one message per loop, oldest first (some have to wait, see canHandle)
    if (queueTail != queueHead && canHandle(msgQueue[queueTail][0])) {
        handleMessage(msgQueue[queueTail][0], msgQueue[queueTail][1], msgQueue[queueTail][2]);
        queueTail = (queueTail + 1) % MSG_QUEUE_SIZE;
    }

    switch (state) {
    case START:
        if (startPressed && !iPressedStart) {
            iPressedStart = true;
            srand(gameTicks);                      // time of the press = a different seed on each board
            linkSend(MSG_PRESSED, 0, 0);
            // TODO: show "Waiting for player 2"
        }

        if (iPressedStart && theyPressedStart && myRoll < 0) roll();   // both pressed: roll

        if (myRoll >= 0 && theirRoll >= 0) {       // both rolls are in
            if (myRoll == theirRoll) {
                theirRoll = -1;                    // tie: forget their roll and both roll again
                roll();
            } else {
                iGoFirst = (myRoll > theirRoll);   // higher roll goes first
                enterState(SETUP);
            }
        }
        break;

    case SETUP:
        readCursor();
        if (rotatePressed) shipHorizontal = !shipHorizontal;

        // ship preview, only redrawn when the cursor moves or the ship rotates
        if (cursorRow != prevCursorRow || cursorCol != prevCursorCol || shipHorizontal != prevShipHorizontal) {
            // TODO: erase the old preview (redraw those squares from myGrid),
            //       then draw the new one, red if shipFits() is false
            prevCursorRow = cursorRow;
            prevCursorCol = cursorCol;
            prevShipHorizontal = shipHorizontal;
        }

        if (lockPressed && shipFits(cursorRow, cursorCol, shipLength[shipNum], shipHorizontal)) {
            placeShip(cursorRow, cursorCol, shipLength[shipNum], shipHorizontal, shipNum + 1);
            drawShip(cursorRow, cursorCol, shipLength[shipNum], shipHorizontal);
            if (useAnimations) {
                // TODO: animations
            }
            shipNum++;                             // next ship: 5 -> 4 -> 3 -> 3 -> 2
            prevCursorRow = prevCursorCol = 255;   // draw the next preview right away

            if (shipNum == NUM_SHIPS) {            // all 5 placed
                waitingForReply = false;
                enterState(iGoFirst ? YOUR_TURN : OPPONENT_TURN);
            }
        }
        break;

    case YOUR_TURN:
    {
        uint32_t turnMs = gameTicks - turnStartMs;

        if (turnMs >= TURN_MS) {                   // out of time: lose the shot
            totalLockMs += TURN_MS;
            shotCount++;
            linkSend(MSG_TIMEOUT, 0, 0);
            waitingForReply = false;
            if (useAnimations) {
                // TODO: animations
            } else {
                // TODO: show "TIME UP"
            }
            enterState(OPPONENT_TURN);
            break;
        }

        uint32_t secondsLeft = (TURN_MS - turnMs + 999) / 1000;   // 8 ... 1
        if (secondsLeft != lastSecondsShown) {
            lastSecondsShown = secondsLeft;
            // TODO: show secondsLeft in the corner
        }

        readCursor();
        if (cursorRow != prevCursorRow || cursorCol != prevCursorCol) {
            // TODO: erase the cursor at prevCursorRow, prevCursorCol, draw it at cursorRow, cursorCol
            prevCursorRow = cursorRow;
            prevCursorCol = cursorCol;
        }

        if (lockPressed) {                         // any square, even one you already shot
            totalLockMs += turnMs;
            shotCount++;
            lastShotRow = cursorRow;
            lastShotCol = cursorCol;
            linkSend(MSG_SHOT, cursorRow, cursorCol);
            waitingForReply = true;
            if (useAnimations) {
                // TODO: animations
            }
            enterState(OPPONENT_TURN);
        }
        break;
    }

    case OPPONENT_TURN:                            // shots and answers are handled in handleMessage()
        if (!showingResult) break;

        if (useAnimations) {
            screenAnimTick(&resultAnim);           // explosion / splash / sink, at most one frame a call
        }

        if (gameTicks - resultStartMs >= FLASH_MS) {   // 2 s result is over
            showingResult = false;
            if (useAnimations) {
                screenAnimStop(&resultAnim);
                if (lastShotSunk) redrawSinkGridLines(lastShotRow, lastShotCol);
            }
            if (myTurnAfterResult) {
                enterState(YOUR_TURN);             // I was shot at: now I shoot
            } else if (useAnimations) {            // I shot: now wait for theirs
                // TODO: animations
            } else {
                // TODO: draw myGrid, "THEIR TURN"
            }
        }
        break;

    case END_GAME:
        if (lockPressed) enterState(START);
        break;
    }
}
