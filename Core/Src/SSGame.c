  #include "SSGame.h"
  #include "leds.h"

  /*
    gameState object? (whatever the C eq of an object is ig),

    -----------------------------------,
    Contains:
    
      STATE_WELCOME,
      STATE_SHOW_SEQUENCE,
      STATE_WAIT_INPUT,
      STATE_GAME_OVER
  */
  typedef enum {             
      WELCOME,
      SHOWING_PATTERN,
      AWAITING_INPUT,
      GAME_OVER //you lose :(
  } gameState; //gonna open up the door when the light shines in...

/*
  current game state as an Enum
*/
static gameState state;
static uint32_t stateStartMs; //time that we entered the state

static void enterState(SimonState next) {
      state = next;                         //new state = input state (`next`)
      stateStartMs = HAL_GetTick();         // ms since boot, like System.bootTimeInMS  (Im java sytnaxing my way through this okay...)

}

void gameInit(void) {
    enterState(WELCOME); //LETS GET IT STARTED IN HERE!!!
}

void SSUpdate(uint32_t buttons) {
    
    uint32_t elapsed = HAL_GetTick() - stateStartMs; // total time elaspsed in the last state; unsigned
    
    switch (state) {
    case WELCOME:
        // wait for a button press, then build a sequence
        break;
        
    case SHOWING_PATTERN:
        // light one LED/tone at a time, using 'elapsed' for timing
        break;
        
    case AWAITING_INPUT:
        // compare each button press to the sequence
        // right -> keep going / next round; wrong -> enterState(STATE_GAME_OVER)
        break;
    case LOGGING:

        break;
    case GAME_OVER:
        //lose conditions 
        break;
    }
//At the edge of madness, in a time of sadness
// An immortal soldier, finds his home
// Proven under fire, over trench and wire
// No fear of death he’s unshakeable
//- Sir Adrian Carton de Wiart 
}
