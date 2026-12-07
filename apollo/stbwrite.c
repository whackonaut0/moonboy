/* The one copy of stb_image_write in the editor. It lives on its own so that export.c, and anything else
 * that needs to save a PNG, links against the same implementation rather than each defining its own. */
#define STB_IMAGE_WRITE_IMPLEMENTATION
#define STBI_WRITE_NO_STDIO_SPRINTF
#include "stb_image_write.h"
