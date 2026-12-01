/* Host-side sound data tools: sfx.txt / music.txt <-> the binary sfx.bin / music.bin that go into a cart.
 * Used by the packer, the emulator and (later) Apollo Editor. Not used on the device. */
#ifndef MB_SOUND_H
#define MB_SOUND_H
#include <stddef.h>
#include <stdint.h>

/* Compile sfx.txt. On success returns 0 and a malloc'd image in *bin (a multiple of MB_SFX_REC_BYTES; the empty text gives
 * *binlen == 0). On failure returns -1 and a message such as "sfx.txt line 12: unknown note 'H4'" in msg. */
int  mb_sfx_compile(const char *text, size_t len, uint8_t **bin, size_t *binlen, char *msg, size_t msgsz);

/* Compile music.txt. n_sfx = number of sfx in the cart (patterns may only refer to existing sfx). */
int  mb_music_compile(const char *text, size_t len, int n_sfx, uint8_t **bin, size_t *binlen, char *msg, size_t msgsz);

/* The other way round, for editors: produce text (malloc'd, NUL-terminated) that compiles back to the same binary. */
char *mb_sfx_decompile(const uint8_t *bin, size_t len);
char *mb_music_decompile(const uint8_t *bin, size_t len);

/* Note name of a pitch number 0..63 ("C1".."D#6"), and the reverse; -1 if the text is not a note. */
const char *mb_pitch_name(int pitch);
int  mb_pitch_parse(const char *s);
#endif
