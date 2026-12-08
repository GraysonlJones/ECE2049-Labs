#include "battleships.h"
#include <stdlib.h>
#include "gameTimer.h"
#include "buttons.h"
#include "Adafruit_ST77xx_Macros.h"
#include "Adafruit_ST7735_API.h"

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

static const uint8_t shipLength[NUM_SHIPS] = {4, 3, 3, 2};   // placed in this order

static gameState state;

// START: who goes first
static bool   iPressedStart, theyPressedStart;     // both players have to press start
static int8_t myRoll, theirRoll;                   // 0-3, -1 = not rolled yet
static bool   iGoFirst;

// SETUP
static uint8_t shipNum;                            // ship being placed: 0-3 = length 4, 3, 3, 2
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
static bool     waitingForReply;                   // I fired, waiting for hit / miss
static bool     iWon;

// 2 s hit / miss result after every shot (both boards show it at the same time)
static bool     showingResult;
static uint32_t resultStartMs;
static bool     myTurnAfterResult;                 // true: I was shot at, my turn is next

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

static void readCursor(void)                       // 0-4095 -> square 0-11
{
    cursorCol = (uint8_t)((uint32_t)readPot(ADC_CHANNEL_0) * GRID_SIZE / 4096);   // x pot, PA0 (A0)
    cursorRow = (uint8_t)((uint32_t)readPot(ADC_CHANNEL_1) * GRID_SIZE / 4096);   // y pot, PA1 (A1)
}


/* ========================================================================== */
/*  drawing ships: each ship square is its own white cube                     */
/* ========================================================================== */

#define SQUARE_PX  9                               // each grid square is 9 x 9 pixels
#define GRID_X     2                               // top left corner of the grid on the screen
#define GRID_Y     10

static void drawGridSquare(uint8_t row, uint8_t col, uint16_t color)
{
    // 1 pixel gap on every side, so the squares of a ship look like separate cubes
    Display_fillRect(GRID_X + col * SQUARE_PX + 1, GRID_Y + row * SQUARE_PX + 1,
                     SQUARE_PX - 2, SQUARE_PX - 2, color);
}

static void drawShip(uint8_t row, uint8_t col, uint8_t length, bool horizontal)
{
    for (uint8_t i = 0; i < length; i++) {
        if (horizontal) drawGridSquare(row, col + i, ST77XX_WHITE);
        else            drawGridSquare(row + i, col, ST77XX_WHITE);
    }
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

static void placeShip(uint8_t row, uint8_t col, uint8_t length, bool horizontal)
{
    for (uint8_t i = 0; i < length; i++) {
        if (horizontal) myGrid[row][col + i] = SHIP;
        else            myGrid[row + i][col] = SHIP;
    }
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
        // TODO: animations
    } else {
        // TODO: draw lastShotRow, lastShotCol red if lastShotHit, yellow if not
    }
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
                myGrid[row][col] = shotGrid[row][col] = EMPTY;
        iPressedStart = false;                     // theyPressedStart is cleared at END_GAME, so an early press isn't lost
        myRoll = theirRoll = -1;
        totalLockMs = shotCount = 0;

        if (useAnimations) {
            // TODO: animations
        } else {
            // TODO: title screen, "Press lock to start"
        }
        break;

    case SETUP:
        shipNum = 0;                               // first ship is the 4 long one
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
        lastShotHit = (myGrid[row][col] == SHIP || myGrid[row][col] == HIT);   // an old hit counts as a hit again
        if (lastShotHit) {
            myGrid[row][col] = HIT;
            if (!shipsLeft()) {                    // that was my last ship
                linkSend(MSG_LOST, 0, 0);
                iWon = false;
                enterState(END_GAME);
                break;
            }
            linkSend(MSG_HIT, row, col);
        } else {
            myGrid[row][col] = MISS;
            linkSend(MSG_MISS, row, col);
        }
        startResult(true);                         // show it on my grid, then it's my turn
        break;

    case MSG_HIT:                                  // answer to my shot
    case MSG_MISS:
        if (state != OPPONENT_TURN || !waitingForReply) break;
        waitingForReply = false;
        lastShotHit = (type == MSG_HIT);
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
    bool lockPressed   = newPresses & btnBlue;     // blue button, PB12 (CN10 pin 16): start / lock a ship / lock a shot
    bool rotatePressed = newPresses & btnYellow;   // yellow button, PC3 (CN7 pin 37): flip the ship in SETUP

    // handle one message per loop, oldest first (some have to wait, see canHandle)
    if (queueTail != queueHead && canHandle(msgQueue[queueTail][0])) {
        handleMessage(msgQueue[queueTail][0], msgQueue[queueTail][1], msgQueue[queueTail][2]);
        queueTail = (queueTail + 1) % MSG_QUEUE_SIZE;
    }

    switch (state) {
    case START:
        if (lockPressed && !iPressedStart) {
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
            placeShip(cursorRow, cursorCol, shipLength[shipNum], shipHorizontal);
            drawShip(cursorRow, cursorCol, shipLength[shipNum], shipHorizontal);
            if (useAnimations) {
                // TODO: animations
            }
            shipNum++;                             // next ship: 4 -> 3 -> 3 -> 2
            prevCursorRow = prevCursorCol = 255;   // draw the next preview right away

            if (shipNum == NUM_SHIPS) {            // all 4 placed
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
            // TODO: animations (runs every loop during the 2 s, e.g. flash the hit / miss)
        }

        if (gameTicks - resultStartMs >= FLASH_MS) {   // 2 s result is over
            showingResult = false;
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
