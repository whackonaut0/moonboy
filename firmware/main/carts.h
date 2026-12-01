#ifndef CARTS_H
#define CARTS_H
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include "moonboy.h"

#define CARTS_MAX 40
typedef struct {
    char name[24];             /* shown in the menu */
    const uint8_t *data;       /* embedded carts: pointer into the firmware image; SD carts: NULL until loaded */
    size_t len;
    char path[96];             /* SD carts */
    bool embedded;
} cart_entry_t;

/* Embedded carts first, then every *.mbc in /sdcard/carts (if a card is mounted). Returns the number of entries. */
int carts_scan(cart_entry_t *out, int max, bool sd_present);

/* The cart's own information (title, author, icon ...), read without loading the whole cart. 0 = ok. */
int carts_meta(const cart_entry_t *e, mb_meta_t *out);

/* The home-screen cart that is built into the firmware image. */
void carts_system(const uint8_t **blob, size_t *len);

/* Make the cart data available. On success blob and len are set; must_free says whether the caller owns the blob.
 * On failure returns non-zero and fills err. */
int carts_load(const cart_entry_t *e, const uint8_t **blob, size_t *len, bool *must_free, char *err, size_t errsz);
#endif
