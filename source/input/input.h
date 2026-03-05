#ifndef INPUT_H
#define INPUT_H

#include "../3d/fixedarithmetics.h"

class Observer;
class FlightModel;

class Input {
private:
    int debugSequenceState;
    char debugBuffer[32];
    int debugBufferLen;

    void handleUnderscoreKey(FlightModel &model);

public:
    Input() : debugSequenceState(0), debugBufferLen(0) {
        debugBuffer[0] = '\0';
    }
    ~Input() {}

    bool isKeyPressed();
    int getKey();

    // Modifier flags (bitmask)
    static const uchar MOD_SHIFT = 1;

    // Returns MOD_* bitmask
    uchar getModifiers();

    bool isShiftDown();

    // Common keys
    static const int KEY_ESC = 27;
    static const int KEY_UP = 0x100 + 72;
    static const int KEY_DOWN = 0x100 + 80;
    static const int KEY_LEFT = 0x100 + 75;
    static const int KEY_RIGHT = 0x100 + 77;
    static const int KEY_PAGEUP = 0x100 + 73;
    static const int KEY_PAGEDOWN = 0x100 + 81;

    // WASD keys
    static const int KEY_W = 'w';
    static const int KEY_A = 'a';
    static const int KEY_S = 's';
    static const int KEY_D = 'd';
    static const int KEY_Q = 'q';
    static const int KEY_Z = 'z';
    static const int KEY_X = 'x';
    static const int KEY_W_SHIFT = 'W';
    static const int KEY_A_SHIFT = 'A';
    static const int KEY_S_SHIFT = 'S';
    static const int KEY_D_SHIFT = 'D';
    static const int KEY_Z_SHIFT = 'Z';
    static const int KEY_X_SHIFT = 'X';
    
    // Screenshot key
    static const int KEY_P = 'p';
    static const int KEY_P_SHIFT = 'P';

    static const int KEY_PLUS = '+';
    static const int KEY_MINUS = '-';

    // Returns false to quit the game loop
    bool handleInput(FlightModel &model, angle_t turnSpeed);
};

#endif