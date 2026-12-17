/* Host-side cartridge packer (desktop tools, emulator, tests). Not used on the device. */
#ifndef MB_PACK_H
#define MB_PACK_H
#include <stddef.h>
#include <stdint.h>

typedef struct { const char *name; const uint8_t *data; size_t len; } mb_pack_file_t;

/* Build a .mbc image from files already in memory. Returns 0 and a malloc'd image in *out. */
int  mb_pack_build(const mb_pack_file_t *files, int n, uint8_t **out, size_t *outlen, char *msg, size_t msgsz);

/* Pack a cart folder: *.lua, sheet.png, map.csv, flags.txt, meta.txt, icon.png, cover.png.
 * Returns 0 on success. msg receives errors (on failure) or warnings (on success, may be empty). */
int  mb_pack_dir(const char *dir, uint8_t **out, size_t *outlen, char *msg, size_t msgsz);

/* Unpack a cart image into a folder for inspection (sheet.bin etc. stay in their packed form). */
int  mb_unpack_to_dir(const uint8_t *blob, size_t len, const char *dir, char *msg, size_t msgsz);

/* Newest modification time (seconds) of anything in the cart folder; used for live reload. */
long mb_dir_stamp(const char *dir);

int  mb_is_dir(const char *path);
uint8_t *mb_read_file(const char *path, size_t *len);   /* malloc'd, NULL on failure */
#endif
