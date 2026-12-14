#ifndef BATTLESHIPS_H
#define BATTLESHIPS_H

/*
  Two-board Battleships. Both boards run the exact same code.
*/

#define GRID_SIZE    10         // 10 x 10 board (matches the 11 px grid in screensGen)
#define NUM_SHIPS    5          // lengths 5, 4, 3, 3, 2
#define TURN_MS      15000      // 15 s to lock a shot
#define FLASH_MS     2000       // hit / miss result shows for 2 s

/*
  gameState: the cases in bsUpdate()
  ---------------------------------
  START          - both players press the joystick, then each board rolls 0-3.
                   Higher roll goes first, a tie rolls again.
  SETUP          - place your 5 ships with the pots, lock each one
  YOUR_TURN      - aim with the pots, lock a shot before TURN_MS runs out
  OPPONENT_TURN  - see if your shot hit (2 s flash), then wait for their shot.
                   When it comes: check your grid, answer, and check if you
                   have any ships left
  END_GAME       - win / lose + your average time to lock a shot
*/
typedef enum {
    START,
    SETUP,
    YOUR_TURN,
    OPPONENT_TURN,
    END_GAME
} gameState;

/*
  msgType: the first byte of every 3-byte message over UART
  every message is { type, row, col } (row/col are 0 if not used)
*/
typedef enum {
    MSG_PRESSED = 'P',    // I pressed start
    MSG_ROLL    = 'D',    // my roll for who goes first (row = 0-3)
    MSG_SHOT    = 'S',    // I fired at row, col
    MSG_HIT     = 'H',    // your shot hit
    MSG_MISS    = 'M',    // your shot missed
    MSG_SUNK    = 'K',    // your shot hit and sank a ship (not the last one, that's MSG_LOST)
    MSG_TIMEOUT = 'T',    // I ran out of time, your turn
    MSG_LOST    = 'L'     // your shot sank my last ship, you win
} msgType;

/**
 * @brief  Set up the UART link and the pots, then show the title screen.
 * @note   Call once in main.c, after the display, ButtonsInit() and startGameTimer() are set up.
 */
void bsInit(void);

/**
 * @brief  Run one pass of the Battleship state machine.
 * @note   Call once per main-loop pass. Reads the joystick, pots and yellow button itself.
 */
void bsUpdate(void);

#endif /* BATTLESHIPS_H */
