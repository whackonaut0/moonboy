/* The director's d-pad art, as palette indices. Generated from assets/dpad.png by tools/gen_dpad.py.
 * Two frames of 39x39 side by side: frame 0 idle, frame 1 pressed. Each frame is a 3x3 grid of
 * DPAD_CELL squares with the four buttons on the cross and the corners empty. */
#ifndef MB_DPAD_DATA_H
#define MB_DPAD_DATA_H
extern const int DPAD_W, DPAD_H, DPAD_CELL;
extern const unsigned char DPAD_PAL[][4];
extern const unsigned char DPAD_PX[];
#endif
