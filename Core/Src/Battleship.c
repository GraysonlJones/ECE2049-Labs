#include "Battleship.h"
#include "screensGen.h"
#include <stdio.h>
#include <string.h>
#include "gameTimer.h"
#include "buttons.h"
#include "Adafruit_ST77xx_Macros.h"
#include "Adafruit_ST7735_API.h"
#include "Adafruit_TFTShield18_API.h"
#include "Adafruit_TFTShield18_Macros.h"

/** Start with animated screens (true) or the still frame 0 versions (false). */
#define USE_ANIMATIONS      true

/** UART baud rate between the two boards. Both boards must match. */
#define LINK_BAUD           115200
/** Bytes per message: { type, row, col }. */
#define MSG_LEN             3
/** Received messages that can wait before new ones are dropped. */
#define MSG_QUEUE_SIZE      4
/** Longest a send can block, in ms. */
#define UART_TX_TIMEOUT_MS  10

/** Sides on the roll for who goes first (rolls 0 to ROLL_SIDES - 1). */
#define ROLL_SIDES          4
/** How often the joystick is read over I2C, in ms. */
#define JOYSTICK_POLL_MS    20

/** ADC1 channel of the x (column) pot, PA0 / A0. */
#define POT_X_CHANNEL       0
/** ADC1 channel of the y (row) pot, PA1 / A1. */
#define POT_Y_CHANNEL       1
/** Number of ADC steps (12 bit). */
#define ADC_FULL_SCALE      4096
/** SMPR code for the pots: 5 = 92.5 ADC cycles. */
#define ADC_SAMPLE_TIME     5
/** Loop count to wait for the ADC regulator (at least 20 us). */
#define ADC_REGULATOR_WAIT  2000
/** Loop count between calibration and enable. */
#define ADC_ENABLE_WAIT     100

/** Screen width in px. */
#define SCREEN_W            160
/** Screen height in px. */
#define SCREEN_H            128
/** Grid line to grid line, in px. Must match the editor's Board grid. */
#define SQUARE_PX           11
/** x of the grid's left line. */
#define GRID_X              9
/** y of the grid's top line. */
#define GRID_Y              17

/** Grid line colour (RGB565). */
#define GRID_COLOR          0x3B76
/** Board screen background (RGB565). */
#define BG_COLOR            0x08E9
/** Water inside the grid (RGB565). */
#define WATER_COLOR         0x1211
/** Cursor, timer and YOU text (RGB565). */
#define YELLOW              0xFEE0
/** THEM, TIME UP, YOU LOSE and the preview that doesn't fit (RGB565). */
#define RED                 0xE8C3
/** Preview outline when the ship fits (RGB565). */
#define GREEN               0x2E4A
/** Shot count on the end screen (RGB565). */
#define GREY                0x8410

/** x of the SHIPS / HITS numbers, TURN text and timer. */
#define HUD_X               124
/** x of the ENEMY / FLEET title. */
#define HUD_TITLE_X         126
/** y of the ENEMY / FLEET title. */
#define HUD_TITLE_Y         9
/** y of the ships-left number. */
#define HUD_SHIPS_Y         33
/** y of the hits number. */
#define HUD_HITS_Y          67
/** y of the YOU / THEM text. */
#define HUD_TURN_Y          98
/** y of the countdown and TIME UP. */
#define HUD_TIMER_Y         112
/** x of TIME UP (left of HUD_X so it fits). */
#define TIME_UP_X           118

/** x of the ships-to-place number on the Place screen. */
#define SIDE_COUNT_X        133
/** y of the ships-to-place number on the Place screen. */
#define SIDE_COUNT_Y        39
/** x of the side box that shows the next ship. */
#define SIDE_BOX_X          133
/** y of the side box that shows the next ship. */
#define SIDE_BOX_Y          69
/** Cells in the side box (fits the longest ship). */
#define SIDE_BOX_ROWS       5
/** x of the next ship in the side box. */
#define SIDE_SHIP_X         135
/** y of the next ship in the side box. */
#define SIDE_SHIP_Y         71

/** y of "Waiting for player 2" on the title screen. */
#define TITLE_PROMPT_Y      112

/** y where the water starts on the end screen. */
#define END_WATER_Y         84
/** y of YOU WIN / YOU LOSE. */
#define END_TITLE_Y         18
/** y of the average time per shot. */
#define END_AVG_Y           44
/** y of the shot count. */
#define END_SHOTS_Y         56
/** y of the carrier or wreck sprite. */
#define END_SHIP_Y          96
/** x of the carrier when you win. */
#define END_CARRIER_X       54
/** x of the wreck when you lose. */
#define END_WRECK_X         72
/** y of "Press joystick to replay". */
#define END_PROMPT_Y        114

/** prevCursorRow / prevCursorCol value that forces a redraw (not a real square). */
#define NO_SQUARE           255

/** Frame of sprSink used as the sunk marker. */
#define SINK_LAST_FRAME     7
/** How far left of the cell the 16 px sink sprite starts. */
#define SINK_OFFSET_X       3

/** Top left pixel inside cell (row, col). Overlay animations are anchored here. */
#define CELL_X(col)  (GRID_X + (col) * SQUARE_PX + 1)
/** @copydoc CELL_X */
#define CELL_Y(row)  (GRID_Y + (row) * SQUARE_PX + 1)

/*
  Two-board Battleships. Both boards run this same file and talk over UART.
  useAnimations = false uses the still (frame 0) version of every screen.
*/
static bool useAnimations = USE_ANIMATIONS;


/* ========================================================================== */
/*  UART link to the other board: USART1, 115200 8N1                          */
/*    PB14 = TX = Arduino D1 (CN9 pin 2), PB15 = RX = Arduino D0 (CN9 pin 1)   */
/*    wire TX -> other board's RX, RX <- other board's TX, and GND to GND     */
/*  Every message is 3 bytes: { type, row, col }                              */
/* ========================================================================== */

static UART_HandleTypeDef huart1;                  // USART1: PB14 (D1) = TX, PB15 (D0) = RX
static uint8_t rxBuffer[MSG_LEN];                  // the message being received on PB15 (RX)

// received messages wait here until bsUpdate() handles them
static uint8_t msgQueue[MSG_QUEUE_SIZE][MSG_LEN];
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
    HAL_UART_Receive_IT(&huart1, rxBuffer, MSG_LEN);   // interrupt when 3 bytes arrive
}

static void linkSend(msgType type, uint8_t row, uint8_t col)
{
    uint8_t message[MSG_LEN] = { (uint8_t)type, row, col };
    HAL_UART_Transmit(&huart1, message, MSG_LEN, UART_TX_TIMEOUT_MS);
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
        HAL_UART_Receive_IT(&huart1, rxBuffer, MSG_LEN);   // wait for the next one
    }
}

void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart)   // an error stops receiving, so start it again
{
    if (huart->Instance == USART1) HAL_UART_Receive_IT(&huart1, rxBuffer, MSG_LEN);
}


/* ========================================================================== */
/*  game data                                                                 */
/* ========================================================================== */

enum { EMPTY = 0, SHIP, HIT, MISS, SUNK };         // what's in a grid square (SUNK only in shotGrid)

static uint8_t myGrid[GRID_SIZE][GRID_SIZE];       // my ships + where they shot me
static uint8_t shotGrid[GRID_SIZE][GRID_SIZE];     // where I shot them (never has SHIP)
static uint8_t shipIdGrid[GRID_SIZE][GRID_SIZE];   // which of my ships is on a square: 0 = none, 1-5 = shipNum + 1

static const uint8_t shipLength[NUM_SHIPS] = {5, 4, 3, 3, 2};   // placed in this order: carrier, battleship, cruiser, cruiser, destroyer
static uint8_t shipRow[NUM_SHIPS], shipCol[NUM_SHIPS];           // where each placed ship starts
static bool    shipHoriz[NUM_SHIPS];
static uint8_t enemySunk;                                        // their ships I've sunk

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
static bool    prevPreviewFit;                     // did the last preview fit?

// turns
static uint32_t turnStartMs;                       // gameTicks when YOUR_TURN started
static uint32_t lastSecondsShown;                  // countdown number on screen
static uint8_t  lastShotRow, lastShotCol;          // square of the last shot (mine or theirs)
static bool     lastShotHit;
static bool     lastShotSunk;                      // that hit sank a ship (plays the sink animation)
static bool     waitingForReply;                   // I fired, waiting for hit / miss
static bool     iWon;
static bool     timedOut;                          // my last turn ran out of time

// 2 s hit / miss result after every shot (both boards show it at the same time)
static bool     showingResult;
static uint32_t resultStartMs;
static bool     myTurnAfterResult;                 // true: I was shot at, my turn is next
static screenAnim_t resultAnim;                    // explosion / splash / sink over the shot square
static screenAnim_t bgAnim;                        // title/place screen animation

// average time to lock a shot
static uint32_t totalLockMs, shotCount;
static uint8_t  avgLockTenths;                     // in 0.1 s, e.g. 34 = 3.4 s


/* ========================================================================== */
/*  pots (cursor), ADC1 set up straight from the registers                    */
/*    x pot (column) wiper -> A0 = PA0 = ADC1 channel 0 (CN8 pin 1)           */
/*    y pot (row)    wiper -> A1 = PA1 = ADC1 channel 1 (CN8 pin 2)           */
/*    other two legs of each pot -> 3V3 and GND (CN6 pins 4 and 6)            */
/* ========================================================================== */

static void potsInit(void)
{
    RCC->AHB2ENR |= RCC_AHB2ENR_GPIOAEN | RCC_AHB2ENR_ADCEN;
    (void)RCC->AHB2ENR;                            // let the clock turn on

    GPIOA->MODER |= (3U << (0 * 2)) | (3U << (1 * 2));   // PA0, PA1 analog
    GPIOA->PUPDR &= ~((3U << (0 * 2)) | (3U << (1 * 2)));

    // ADC clock = HCLK / 1 = 32 MHz
    ADC12_COMMON->CCR = (ADC12_COMMON->CCR & ~ADC_CCR_CKMODE) | ADC_CCR_CKMODE_0;

    // wake up and start the regulator, needs 20 us
    ADC1->CR &= ~ADC_CR_DEEPPWD;
    ADC1->CR |= ADC_CR_ADVREGEN;
    for (volatile uint32_t i = 0; i < ADC_REGULATOR_WAIT; i++) {}

    ADC1->OR |= ADC_OR_OP0;                        // connect channel 0 to PA0 (off by default)

    // calibrate (single ended)
    ADC1->CR &= ~ADC_CR_ADCALDIF;
    ADC1->CR |= ADC_CR_ADCAL;
    while (ADC1->CR & ADC_CR_ADCAL) {}
    for (volatile uint32_t i = 0; i < ADC_ENABLE_WAIT; i++) {}   // a few ADC clocks before ADEN

    // enable
    ADC1->ISR = ADC_ISR_ADRDY;                     // write 1 to clear
    ADC1->CR |= ADC_CR_ADEN;
    while (!(ADC1->ISR & ADC_ISR_ADRDY)) {}

    // 92.5 cycle sample time on both channels, pots are high resistance
    ADC1->SMPR1 = (ADC_SAMPLE_TIME << ADC_SMPR1_SMP0_Pos) | (ADC_SAMPLE_TIME << ADC_SMPR1_SMP1_Pos);
}

static uint16_t readPot(uint8_t channel)           // returns 0-4095
{
    ADC1->SQR1 = (uint32_t)channel << ADC_SQR1_SQ1_Pos;   // one conversion of this channel
    ADC1->CR |= ADC_CR_ADSTART;
    while (!(ADC1->ISR & ADC_ISR_EOC)) {}
    return (uint16_t)ADC1->DR;                     // reading DR clears EOC
}

static void readCursor(void)                       // 0-4095 -> square 0-9
{
    cursorCol = (uint8_t)((uint32_t)readPot(POT_X_CHANNEL) * GRID_SIZE / ADC_FULL_SCALE);
    cursorRow = (uint8_t)((uint32_t)readPot(POT_Y_CHANNEL) * GRID_SIZE / ADC_FULL_SCALE);
}

// True once per joystick press (not while held). Reads the TFT shield over I2C every 20 ms.
static bool joystickPressed(void)
{
    static uint32_t lastReadMs = 0;
    static bool wasDown = false;

    if (gameTicks - lastReadMs < JOYSTICK_POLL_MS) return false;
    lastReadMs = gameTicks;

    bool down = !(TFTShield18_readButtons() & TFTSHIELD_BUTTON_IN);   // active low
    bool justPressed = down && !wasDown;
    wasDown = down;
    return justPressed;
}


/* ========================================================================== */
/*  drawing                                                                   */
/* ========================================================================== */

static void text(int16_t x, int16_t y, uint8_t size, uint16_t color, const char *s)
{
    Display_setTextSize(size, size);
    Display_setTextColor(color);
    Display_setCursor(x, y);
    Display_print(s);
}

static void textCentered(int16_t y, uint8_t size, uint16_t color, const char *s)
{
    text((int16_t)((SCREEN_W - (int)strlen(s) * 6 * size) / 2), y, size, color, s);
}

static const sprite_t *shipSprite(uint8_t length)
{
    switch (length) {
    case 5:  return &sprCarrier[0];
    case 4:  return &sprBattleship[0];
    case 3:  return &sprCruiser[0];
    default: return &sprDestroyer[0];
    }
}

static void drawShip(uint8_t row, uint8_t col, uint8_t length, bool horizontal)
{
    spriteDraw(shipSprite(length), CELL_X(col) + 1, CELL_Y(row) + 1, !horizontal);
}

static void drawMyShips(void)                      // every ship placed so far
{
    for (uint8_t i = 0; i < shipNum; i++) drawShip(shipRow[i], shipCol[i], shipLength[i], shipHoriz[i]);
}

static void drawMarker(uint8_t value, uint8_t row, uint8_t col)
{
    if (value == HIT)  spriteDraw(&sprHit[0],  CELL_X(col) + 1, CELL_Y(row) + 1, false);
    if (value == MISS) spriteDraw(&sprMiss[0], CELL_X(col) + 1, CELL_Y(row) + 1, false);
    if (value == SUNK) spriteDraw(&sprSink[SINK_LAST_FRAME], CELL_X(col) - SINK_OFFSET_X, CELL_Y(row) + 1, false);   // last frame of the sink animation
}

// empty water + the grid lines around one cell
static void clearCell(uint8_t row, uint8_t col)
{
    Display_fillRect(CELL_X(col), CELL_Y(row), SQUARE_PX - 1, SQUARE_PX - 1, WATER_COLOR);
    Display_drawRect(CELL_X(col) - 1, CELL_Y(row) - 1, SQUARE_PX + 1, SQUARE_PX + 1, GRID_COLOR);
}

static void drawCellBox(uint8_t row, uint8_t col, uint16_t color)
{
    Display_drawRect(CELL_X(col) - 1, CELL_Y(row) - 1, SQUARE_PX + 1, SQUARE_PX + 1, color);
}

static uint8_t countCells(uint8_t grid[GRID_SIZE][GRID_SIZE], uint8_t value)
{
    uint8_t n = 0;
    for (int row = 0; row < GRID_SIZE; row++)
        for (int col = 0; col < GRID_SIZE; col++)
            if (grid[row][col] == value) n++;
    return n;
}

static void hudNumber(int16_t y, uint8_t n)        // size 2 number under SHIPS or HITS
{
    char s[4];
    snprintf(s, sizeof s, "%u", n);
    Display_fillRect(HUD_X, y, 34, 16, BG_COLOR);
    text(HUD_X, y, 2, ST77XX_WHITE, s);
}


/* ========================================================================== */
/*  game logic helpers                                                        */
/* ========================================================================== */

static uint32_t randSeed;                          // set from gameTicks when start is pressed

static uint32_t nextRandom(void)                   // simple random number, no malloc like rand()
{
    randSeed = randSeed * 1103515245u + 12345u;
    return randSeed >> 16;
}

static void roll(void)                             // my roll for who goes first, sent to the other board
{
    myRoll = (int8_t)(nextRandom() % ROLL_SIDES);
    linkSend(MSG_ROLL, (uint8_t)myRoll, 0);
}

// square i of a ship that starts at (row, col): ships go right or down
static uint8_t shipSquareRow(uint8_t row, uint8_t i, bool horizontal) { return horizontal ? row : row + i; }
static uint8_t shipSquareCol(uint8_t col, uint8_t i, bool horizontal) { return horizontal ? col + i : col; }

// is the whole ship on the grid and not on top of another ship?
static bool shipFits(uint8_t row, uint8_t col, uint8_t length, bool horizontal)
{
    for (uint8_t i = 0; i < length; i++) {
        uint8_t r = shipSquareRow(row, i, horizontal);
        uint8_t c = shipSquareCol(col, i, horizontal);
        if (r >= GRID_SIZE || c >= GRID_SIZE) return false;
        if (myGrid[r][c] != EMPTY) return false;
    }
    return true;
}

static void placeShip(uint8_t row, uint8_t col, uint8_t length, bool horizontal, uint8_t id)
{
    for (uint8_t i = 0; i < length; i++) {
        uint8_t r = shipSquareRow(row, i, horizontal);
        uint8_t c = shipSquareCol(col, i, horizontal);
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

static uint8_t myShipsLeft(void)
{
    uint8_t n = 0;
    for (uint8_t i = 0; i < NUM_SHIPS; i++)
        if (!shipSunk(i + 1)) n++;
    return n;
}


/* ========================================================================== */
/*  full screens and HUD                                                      */
/* ========================================================================== */

// SHIPS, HITS and TURN on the right of the board screen
static void drawHud(bool enemyView, bool myTurn)
{
    Display_fillRect(HUD_TITLE_X, HUD_TITLE_Y, 30, 8, BG_COLOR);
    text(HUD_TITLE_X, HUD_TITLE_Y, 1, ST77XX_WHITE, enemyView ? "ENEMY" : "FLEET");
    hudNumber(HUD_SHIPS_Y, enemyView ? NUM_SHIPS - enemySunk : myShipsLeft());
    hudNumber(HUD_HITS_Y, enemyView ? countCells(shotGrid, HIT) + countCells(shotGrid, SUNK) : countCells(myGrid, HIT));
    Display_fillRect(HUD_X, HUD_TURN_Y, 30, 8, BG_COLOR);
    text(HUD_X, HUD_TURN_Y, 1, myTurn ? YELLOW : RED, myTurn ? "YOU" : "THEM");
}

static void drawShotScreen(bool myTurn)            // my shots at them
{
    screenBoard();
    for (int row = 0; row < GRID_SIZE; row++)
        for (int col = 0; col < GRID_SIZE; col++)
            drawMarker(shotGrid[row][col], row, col);
    drawHud(true, myTurn);
}

static void drawFleetScreen(void)                  // my ships, plus the shots fired at me
{
    screenBoard();
    drawMyShips();
    for (int row = 0; row < GRID_SIZE; row++)
        for (int col = 0; col < GRID_SIZE; col++)
            if (myGrid[row][col] == HIT || myGrid[row][col] == MISS) drawMarker(myGrid[row][col], row, col);
    drawHud(false, false);
    if (timedOut) text(TIME_UP_X, HUD_TIMER_Y, 1, RED, "TIME UP");
}

// ships left to place + the next ship, on the right of the Place screen
static void drawPlaceSide(void)
{
    char s[2] = { (char)('0' + NUM_SHIPS - shipNum), 0 };
    Display_fillRect(SIDE_COUNT_X, SIDE_COUNT_Y, 12, 16, BG_COLOR);
    text(SIDE_COUNT_X, SIDE_COUNT_Y, 2, ST77XX_WHITE, s);

    Display_fillRect(SIDE_BOX_X + 1, SIDE_BOX_Y + 1, SQUARE_PX - 1, SIDE_BOX_ROWS * SQUARE_PX, BG_COLOR);
    for (int k = 1; k < SIDE_BOX_ROWS; k++) Display_drawFastHLine(SIDE_BOX_X, SIDE_BOX_Y + SQUARE_PX * k, SQUARE_PX + 1, GRID_COLOR);
    if (shipNum < NUM_SHIPS) spriteDraw(shipSprite(shipLength[shipNum]), SIDE_SHIP_X, SIDE_SHIP_Y, true);
}

static void drawPreview(uint8_t row, uint8_t col, uint8_t length, bool horizontal, bool fits)
{
    if (fits) drawShip(row, col, length, horizontal);
    for (uint8_t i = 0; i < length; i++) {
        uint8_t r = shipSquareRow(row, i, horizontal);
        uint8_t c = shipSquareCol(col, i, horizontal);
        if (r < GRID_SIZE && c < GRID_SIZE) drawCellBox(r, c, fits ? GREEN : RED);
        //green = i fits!
        //red = i dont fits :(
    }
}

static void erasePreview(uint8_t row, uint8_t col, uint8_t length, bool horizontal, bool fit)
{
    for (uint8_t i = 0; i < length; i++) {
        uint8_t r = shipSquareRow(row, i, horizontal);
        uint8_t c = shipSquareCol(col, i, horizontal);
        if (r >= GRID_SIZE || c >= GRID_SIZE) continue;
        if (fit) clearCell(r, c);
        else     drawCellBox(r, c, GRID_COLOR);
    }
    if (!fit) drawMyShips();                       // the red boxes may have crossed a placed ship
}

static void drawEndScreen(void)
{
    char s[24];
    Display_fillScreen(BG_COLOR);
    Display_fillRect(0, END_WATER_Y, SCREEN_W, SCREEN_H - END_WATER_Y, WATER_COLOR);
    textCentered(END_TITLE_Y, 2, iWon ? YELLOW : RED, iWon ? "YOU WIN" : "YOU LOSE");
    snprintf(s, sizeof s, "avg %u.%u s/shot", avgLockTenths / 10, avgLockTenths % 10);
    textCentered(END_AVG_Y, 1, ST77XX_WHITE, s);
    snprintf(s, sizeof s, "%lu shots", (unsigned long)shotCount);
    textCentered(END_SHOTS_Y, 1, GREY, s);
    if (iWon) spriteDraw(&sprCarrier[0], END_CARRIER_X, END_SHIP_Y, false);
    else      spriteDraw(&sprSink[SINK_LAST_FRAME], END_WRECK_X, END_SHIP_Y, false);
    textCentered(END_PROMPT_Y, 1, ST77XX_WHITE, "Press joystick to replay");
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
        // on my own fleet a sunk square just shows as a hit
        uint8_t marker = !lastShotHit ? MISS : (lastShotSunk && !myTurnNext) ? SUNK : HIT;
        drawMarker(marker, lastShotRow, lastShotCol);
    }
    if (myTurnNext) drawHud(false, false);         // update SHIPS / HITS
    else            drawHud(true, true);
}

// the sink sprite is 16 px wide, 3 px past each side of the cell, and its erases paint water
// over the grid lines on both sides of the cell: put them back
static void redrawSinkGridLines(uint8_t row, uint8_t col)
{
    Display_drawFastVLine(CELL_X(col) - 1,         CELL_Y(row), SQUARE_PX - 1, GRID_COLOR);
    Display_drawFastVLine(CELL_X(col) + SQUARE_PX - 1, CELL_Y(row), SQUARE_PX - 1, GRID_COLOR);
}


/* ========================================================================== */
/*  state machine                                                             */
/* ========================================================================== */

// runs once when a state starts
static void enterState(gameState next)
{
    state = next;
    screenAnimStop(&bgAnim);

    switch (state) {
    case START:
        for (int row = 0; row < GRID_SIZE; row++)
            for (int col = 0; col < GRID_SIZE; col++)
                myGrid[row][col] = shotGrid[row][col] = shipIdGrid[row][col] = EMPTY;
        iPressedStart = false;                     // theyPressedStart is cleared at END_GAME, so an early press isn't lost
        myRoll = theirRoll = -1;
        totalLockMs = shotCount = 0;
        enemySunk = 0;
        timedOut = false;

        if (useAnimations) screenAnimStart(&bgAnim, &screenTitleAnim, 0, 0);
        else               screenTitle();
        break;

    case SETUP:
        shipNum = 0;                               // first ship is the 5 long carrier
        shipHorizontal = true;
        prevCursorRow = prevCursorCol = NO_SQUARE;       // forces the first preview to be drawn
        if (useAnimations) screenAnimStart(&bgAnim, &screenPlaceAnim, 0, 0);
        else               screenPlace();
        drawPlaceSide();
        break;

    case YOUR_TURN:
        turnStartMs = gameTicks;
        lastSecondsShown = 0;
        prevCursorRow = prevCursorCol = NO_SQUARE;       // forces the cursor to be drawn
        timedOut = false;
        drawShotScreen(true);
        break;

    case OPPONENT_TURN:
        if (!waitingForReply) drawFleetScreen();   // after firing, stay on the shot grid for the result
        break;

    case END_GAME:
        theyPressedStart = false;
        avgLockTenths = shotCount ? totalLockMs / shotCount / 100 : 0;
        drawEndScreen();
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
        shotGrid[lastShotRow][lastShotCol] = lastShotSunk ? SUNK : lastShotHit ? HIT : MISS;
        if (lastShotSunk) enemySunk++;
        startResult(false);                        // show it on my shot grid, then wait for their shot
        break;

    case MSG_LOST:                                 // my shot sank their last ship
        if (state != OPPONENT_TURN || !waitingForReply) break;
        waitingForReply = false;
        shotGrid[lastShotRow][lastShotCol] = SUNK;
        enemySunk = NUM_SHIPS;
        iWon = true;
        enterState(END_GAME);
        break;

    case MSG_TIMEOUT:                              // they ran out of time
        if (state == OPPONENT_TURN && !waitingForReply) enterState(YOUR_TURN);
        break;
    }
}

// START: wait for both joysticks, then roll for who goes first
static void updateStart(bool lockPressed)
{
    if (lockPressed && !iPressedStart) {
        iPressedStart = true;
        randSeed = gameTicks;                  // time of the press = a different seed on each board
        linkSend(MSG_PRESSED, 0, 0);
        screenAnimStop(&bgAnim);               // the title animation would redraw "Press the joystick"
        Display_fillRect(0, TITLE_PROMPT_Y, SCREEN_W, 8, WATER_COLOR);
        textCentered(TITLE_PROMPT_Y, 1, ST77XX_WHITE, "Waiting for player 2");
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
}

// SETUP: move the preview with the pots, rotate it, lock each ship in
static void updateSetup(bool lockPressed, bool rotatePressed)
{
    readCursor();
    if (rotatePressed) shipHorizontal = !shipHorizontal;

    // ship preview, only redrawn when the cursor moves or the ship rotates
    if (cursorRow != prevCursorRow || cursorCol != prevCursorCol || shipHorizontal != prevShipHorizontal) {
        uint8_t length = shipLength[shipNum];
        if (prevCursorRow != NO_SQUARE) erasePreview(prevCursorRow, prevCursorCol, length, prevShipHorizontal, prevPreviewFit);
        prevPreviewFit = shipFits(cursorRow, cursorCol, length, shipHorizontal);
        drawPreview(cursorRow, cursorCol, length, shipHorizontal, prevPreviewFit);
        prevCursorRow = cursorRow;
        prevCursorCol = cursorCol;
        prevShipHorizontal = shipHorizontal;
    }

    if (lockPressed && shipFits(cursorRow, cursorCol, shipLength[shipNum], shipHorizontal)) {
        uint8_t length = shipLength[shipNum];
        placeShip(cursorRow, cursorCol, length, shipHorizontal, shipNum + 1);
        shipRow[shipNum]   = cursorRow;
        shipCol[shipNum]   = cursorCol;
        shipHoriz[shipNum] = shipHorizontal;
        for (uint8_t i = 0; i < length; i++)      // green boxes back to grid lines, then the ship on top
            drawCellBox(shipSquareRow(cursorRow, i, shipHorizontal), shipSquareCol(cursorCol, i, shipHorizontal), GRID_COLOR);
        drawShip(cursorRow, cursorCol, length, shipHorizontal);
        shipNum++;                             // next ship: 5 -> 4 -> 3 -> 3 -> 2
        drawPlaceSide();
        prevCursorRow = prevCursorCol = NO_SQUARE;   // draw the next preview right away

        if (shipNum == NUM_SHIPS) {            // all 5 placed
            waitingForReply = false;
            enterState(iGoFirst ? YOUR_TURN : OPPONENT_TURN);
        }
    }
}

// YOUR_TURN: countdown, aim with the pots, lock a shot
static void updateYourTurn(bool lockPressed)
{
    uint32_t turnMs = gameTicks - turnStartMs;

    if (turnMs >= TURN_MS) {                   // out of time: lose the shot
        totalLockMs += TURN_MS;
        shotCount++;
        linkSend(MSG_TIMEOUT, 0, 0);
        waitingForReply = false;
        timedOut = true;                       // the fleet screen shows TIME UP
        enterState(OPPONENT_TURN);
        return;
    }

    uint32_t secondsLeft = (TURN_MS - turnMs + 999) / 1000;
    if (secondsLeft != lastSecondsShown) {
        lastSecondsShown = secondsLeft;
        char s[12];
        snprintf(s, sizeof s, "%lus", (unsigned long)secondsLeft);
        Display_fillRect(HUD_X, HUD_TIMER_Y, 18, 8, BG_COLOR);
        text(HUD_X, HUD_TIMER_Y, 1, YELLOW, s);
    }

    readCursor();
    if (cursorRow != prevCursorRow || cursorCol != prevCursorCol) {
        if (prevCursorRow != NO_SQUARE) {
            drawCellBox(prevCursorRow, prevCursorCol, GRID_COLOR);
            if (shotGrid[prevCursorRow][prevCursorCol] == SUNK)   // the sink marker sits over the grid lines
                drawMarker(SUNK, prevCursorRow, prevCursorCol);
        }
        drawCellBox(cursorRow, cursorCol, YELLOW);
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
        Display_fillRect(HUD_X, HUD_TIMER_Y, 18, 8, BG_COLOR);   // countdown off, the yellow box stays on the target
        enterState(OPPONENT_TURN);
    }
}

// OPPONENT_TURN: run the 2 s result. Shots and answers are handled in handleMessage()
static void updateResult(void)
{
    if (!showingResult) return;

    if (useAnimations) screenAnimTick(&resultAnim);    // explosion / splash / sink, at most one frame a call

    if (gameTicks - resultStartMs >= FLASH_MS) {   // 2 s result is over
        showingResult = false;
        if (useAnimations) {
            screenAnimStop(&resultAnim);
            if (lastShotSunk) redrawSinkGridLines(lastShotRow, lastShotCol);
        }
        if (myTurnAfterResult) enterState(YOUR_TURN);   // I was shot at: now I shoot
        else                   drawFleetScreen();       // I shot: now wait for theirs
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
    bool rotatePressed = buttonsUpdate() & btnYellow;   // yellow button, PC3 (CN7 pin 37): flip the ship in SETUP
    bool lockPressed   = joystickPressed();             // joystick in: start / lock a ship / lock a shot / replay

    if (useAnimations) screenAnimTick(&bgAnim);

    // handle one message per loop, oldest first (some have to wait, see canHandle)
    if (queueTail != queueHead && canHandle(msgQueue[queueTail][0])) {
        handleMessage(msgQueue[queueTail][0], msgQueue[queueTail][1], msgQueue[queueTail][2]);
        queueTail = (queueTail + 1) % MSG_QUEUE_SIZE;
    }

    switch (state) {
    case START:         updateStart(lockPressed);                break;
    case SETUP:         updateSetup(lockPressed, rotatePressed); break;
    case YOUR_TURN:     updateYourTurn(lockPressed);             break;
    case OPPONENT_TURN: updateResult();                          break;
    case END_GAME:      if (lockPressed) enterState(START);      break;
    }
}
