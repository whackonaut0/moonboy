#ifndef LAUNCHER_H
#define LAUNCHER_H
#include <stdint.h>
#include "carts.h"
#include "moonboy.h"

/* Draw the cart menu into a 160x120 frame buffer of colour ids, using palette MB_UI_PALETTE. */
void launcher_draw(uint8_t *fb, const cart_entry_t *list, int n, int sel, const char *msg, const char *status);
#endif
