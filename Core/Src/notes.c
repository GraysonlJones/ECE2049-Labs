#include "notes.h"
#include "buzzer.h"

extern Buzzer buzzer1;
extern Note const scale[NUM_NOTES];

// pitch each button beeps when pressed, as an index into scale (starts at A)
static const uint32_t noteIndex[4] = { 1, 3, 5, 7 };  // A#, C, D, E

#define bpm    161
#define stepMs (60000 / bpm / 4)   // one sixteenth note = one '-' in the tab (93 ms)

/*
  every pitch in the song, locked to one button so the same note is always the
  same button + color. Low E is background: the buzzer plays it, the player doesn't.
  { pad, hz, durationMs }   len = sixteenths until the next note
*/
#define e(len)      { padNone, OCTAVE_DOWN(NOTE_E, 2), (len) * stepMs }   // E    329 Hz  tab row 2 e
#define aS(len)     { 0,       NOTE_A_SHARP,           (len) * stepMs }   // A#   474 Hz  tab row 2 A
#define b(len)      { 0,       NOTE_B,                 (len) * stepMs }   // B    494 Hz  tab row 2 b
#define c(len)      { 1,       NOTE_C,                 (len) * stepMs }   // C    523 Hz  tab row 3 c
#define d(len)      { 2,       NOTE_D,                 (len) * stepMs }   // D    587 Hz  tab row 3 d
#define highE(len)  { 3,       NOTE_E,                 (len) * stepMs }   // E+   659 Hz  tab row 3 e

// the song: 92 notes, 32 for the player 
static const songNote song[] = {
    
    e(2), e(2), highE(2), e(2), e(2), d(2), e(2), e(2), c(2), e(2), e(2), aS(2), e(2),
    
    e(2), b(2), c(2), e(2), e(2), highE(2), e(2), e(2), d(2), e(2), e(2), c(2), e(2),
    
    e(2), aS(10), e(2), e(2), highE(2), e(2), e(2), d(2), e(2),
    
    e(2), c(2), e(2), e(2), aS(2), e(2), e(2), b(2), c(2), e(2), e(2), highE(2), e(2),
    
    e(2), d(2), e(2), e(2), c(2), e(2), e(2), aS(10), e(2),
    
    e(2), highE(2), e(2), e(2), d(2), e(2), e(2), c(2), e(2), e(2), aS(2), e(2), e(2),
    
    b(2), c(2), e(2), e(2), highE(2), e(2), e(2), d(2), e(2), e(2), c(2), e(2), e(2),
    
    aS(10), e(2), e(2), highE(2), e(2), e(2), d(2), e(2), e(2),
};

#define songLen (sizeof(song) / sizeof(song[0]))

uint32_t songLength(void)
{
    return songLen;
}

uint32_t songPlayableCount(void)
{
    uint32_t count = 0;
    for (uint32_t i = 0; i < songLen; i++)
        if (song[i].pad != padNone) count++;
    return count;
}

const songNote *songNoteAt(uint32_t i)
{
    return i < songLen ? &song[i] : NULL;
}

void notePlay(uint8_t pad)
{
    buzzerSetNote(&buzzer1, scale[noteIndex[pad]], 1);
    buzzerEnable(&buzzer1);
}

void playHz(uint16_t hz)
{
    buzzerSetNote(&buzzer1, hz, 1);
    buzzerEnable(&buzzer1);
}

void noteStop(void)
{
    buzzerDisable(&buzzer1);
}

// In the first age, in the first battle, when the shadows first lengthened, one stood. 
// He chose the path of perpetual torment. 
// In his ravenous hatred he found no peace. 
// And with boiling blood he scoured the Umbral Plains seeking vengeance against the dark lords who had wronged him. 
// And those that tasted the bite of his sword named him... 
// The Doom Slayer...
// ⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⡿⡿⢿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿
// ⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⡾⠋⠙⡟⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿
// ⣿⢿⣿⢿⣿⣿⣿⣿⣿⣿⡟⣧⠀⠀⢸⣟⣿⣿⣿⣿⣿⣿⣿⡿⢿⣿⣿⣿⣿⣿
// ⠃⠎⠀⠀⢸⡏⣹⣿⣿⣿⣿⣿⠀⠀⠀⣿⣿⣿⣿⣿⣿⣿⣿⠱⡇⠀⢻⡟⢿⣿
// ⣦⣙⠲⣖⣏⣾⣿⢿⣿⣿⣿⣿⠀⠀⠀⢾⣿⣿⣿⣿⣿⣿⣿⣷⣌⣓⣮⣇⣼⣿
// ⣿⣿⣿⣿⣿⣿⣿⣿⣿⡿⠿⠟⠿⠶⠰⠿⠿⠿⠿⠿⠿⠿⠿⠿⠿⣿⢿⣿⣿⣿
// ⣿⣿⣿⣿⠿⠿⠿⠈⢹⣤⣤⣤⡤⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⢈⣿⢸
// ⣿⣿⣿⣿⣆⠑⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⠀⣺⣿⣟⣓⡲⢆⠀⠀⣀⣾⣧⣿
// ⣿⣿⣿⣿⣿⣿⣮⣬⣤⣤⣅⣠⣶⣾⡄⠀⠀⢠⣿⠛⡿⢿⡿⣌⣲⣿⣯⣾⣿⣿
// ⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣟⣿⣿⣿⣿⠀⠀⠀⣿⡄⢇⠀⢹⠸⣿⣿⣿⣿⣿⣿
// ⣿⣿⣿⣿⣿⣿⣿⡿⣱⣾⣿⣿⣿⣿⣿⠀⠀⢠⣷⣻⠘⡆⠀⠇⢻⣿⣿⣿⣿⣿
// ⣿⣿⣿⣿⣿⡟⡨⠀⠈⢃⢻⣿⣿⣿⡇⠀⠀⣿⣿⣿⢂⡿⠀⠸⣿⣿⣿⣿⣿⣿
// ⣿⣿⣿⣿⣿⣇⢃⠀⠀⢸⠸⣿⣿⣿⡇⠀⠀⣿⣿⡟⡾⠀⠀⢰⣿⣿⣿⣿⣿⣿
// ⣿⣿⣿⣿⣿⣿⣎⢣⡀⠀⢣⠹⣿⣿⡇⠀⠀⣿⢛⠜⠁⠀⢠⢾⣿⣿⣿⣿⣿⣿
// ⣿⣿⣿⣿⣿⣿⣿⣦⠑⡀⠀⠑⣝⣿⡇⠀⠀⠘⠃⠀⢀⣠⣿⣿⣿⣿⣿⣿⣿⣿
// ⣿⣿⣿⣿⣿⣿⣿⣿⣷⡘⡄⠀⢸⣿⠇⠀⠀⠀⢀⣤⣾⣿⣿⣿⣿⣿⣿⣿⣿⣿
// ⡿⢿⣿⣿⣿⣿⡟⢿⡟⠧⠬⠟⠛⠁⠀⠀⠀⣤⣾⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿
// ⢁⡅⠈⠁⣦⢘⣷⡌⢇⠀⠀⠀⠀⠀⠀⠀⣼⣿⣿⣿⣿⣿⠟⠈⠀⠀⡈⢹⣿⣿
// ⠘⠀⣤⢰⡇⣿⣿⣿⡈⢇⣀⣤⠾⡏⠀⠀⣿⣿⣿⣿⣿⣿⡆⢠⠀⢀⡼⠇⣿⣿
// ⣷⣦⣙⠾⣠⣿⣿⣿⣿⣦⣯⣿⡞⠁⣸⠀⣿⣿⣿⣿⣿⣿⣿⣦⣘⣫⣴⣿⣿⣿
// ⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⠀⣆⢀⠈⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿
// ⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣇⠙⢊⣴⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿