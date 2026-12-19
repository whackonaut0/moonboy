#include "cover.h"
#include "sheets.h"
#include "moonboy.h"
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

unsigned char *stbi_load_from_memory(const unsigned char *, int, int *, int *, int *, int);
void stbi_image_free(void *);

void cover_init(cover_t *c)
{
    memset(c, 0, sizeof *c);
    snprintf(c->msg, sizeof c->msg, "Drop a PNG here (64 x 96 max).");
}

void cover_free(cover_t *c)
{
    if (!c) return;
    if (c->tex) { SDL_DestroyTexture(c->tex); c->tex = NULL; }
    free(c->shade); c->shade = NULL;
    c->loaded = 0; c->w = c->h = 0;
    snprintf(c->msg, sizeof c->msg, "Drop a PNG here (64 x 96 max).");
    c->warn = 0;
}

/* <folder of the project>/cover.png. A project with no folder keeps cover.png in the current
   directory, which is where the exporter looks for it too. */
void cover_path_for(const char *proj, char *out, size_t n)
{
    size_t dl = 0;
    const char *slash = NULL;
    for (const char *p = proj ? proj : ""; *p; p++) if (*p == '/' || *p == '\\') slash = p;
    if (slash) dl = (size_t)(slash - proj) + 1;
    if (dl >= n) dl = n ? n - 1 : 0;
    if (dl && n) memcpy(out, proj, dl);
    if (n) snprintf(out + dl, n - dl, "cover.png");
}

static void set_msg(cover_t *c, int warn, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(c->msg, sizeof c->msg, fmt, ap);
    va_end(ap);
    c->warn = warn;
}

int cover_import(cover_t *c, const char *src, const char *proj, SDL_Renderer *r)
{
    if (!c || !src || !*src) return 0;
    FILE *f = fopen(src, "rb");
    if (!f) { set_msg(c, 2, "Could not open that file."); return 0; }
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    if (n <= 0 || n > 64L * 1024 * 1024) {
        fclose(f); set_msg(c, 2, "Could not read that file as a PNG."); return 0;
    }
    unsigned char *buf = malloc((size_t)n);
    if (!buf) { fclose(f); set_msg(c, 2, "Not enough memory to read that file."); return 0; }
    if (fread(buf, 1, (size_t)n, f) != (size_t)n) {
        fclose(f); free(buf); set_msg(c, 2, "Could not read that file as a PNG."); return 0;
    }
    fclose(f);

    int w = 0, h = 0, comp = 0;
    unsigned char *px = stbi_load_from_memory(buf, (int)n, &w, &h, &comp, 4);
    if (!px) { free(buf); set_msg(c, 2, "Could not read that file as a PNG."); return 0; }
    if (w < 1 || h < 1 || w > MB_COVER_W || h > MB_COVER_H) {
        set_msg(c, 2, "Cover is %dx%d; the maximum is %dx%d. Choose a smaller image.",
                w, h, MB_COVER_W, MB_COVER_H);
        stbi_image_free(px); free(buf);
        return 0;
    }

    unsigned char *shade = malloc((size_t)w * h);
    if (!shade) {
        stbi_image_free(px); free(buf);
        set_msg(c, 2, "Not enough memory to read that cover."); return 0;
    }
    long bad_px = 0; unsigned bad_rgb[4]; int nbad = 0, matched = -1;
    int verdict = art_classify_rgba(px, w, h, shade, &bad_px, bad_rgb, &nbad, &matched);
    if (verdict == IMP_DIRTY) {
        char tail[96] = "";
        for (int k = 0; k < nbad && k < 3; k++) {
            char one[24];
            snprintf(one, sizeof one, "%s%06X", k ? ", " : " ", bad_rgb[k]);
            strncat(tail, one, sizeof tail - strlen(tail) - 1);
        }
        set_msg(c, 1, "%ld pixels are not console colours (%s%s). They were snapped to the nearest "
                "grey - redraw in the guide greys or in one palette.",
                bad_px, tail, nbad > 3 ? ", ..." : "");
    } else if (verdict == IMP_PALETTE) {
        set_msg(c, 0, "Clean: drawn in palette %d, %s.", matched, pal_name(matched));
    } else {
        set_msg(c, 0, "Clean: drawn in the five guide greys.");
    }

    /* Write the author's PNG beside the project, byte for byte. The read happened above, so
       re-dropping the project's own cover.png is safe too. */
    char dst[700];
    cover_path_for(proj, dst, sizeof dst);
    FILE *out = fopen(dst, "wb");
    if (!out || fwrite(buf, 1, (size_t)n, out) != (size_t)n) {
        if (out) fclose(out);
        free(shade); stbi_image_free(px); free(buf);
        set_msg(c, 2, "Could not save cover.png beside the project.");
        return 0;
    }
    fclose(out);

    SDL_Texture *tex = NULL;
    if (r) {
        Uint32 *rgba = malloc((size_t)w * h * 4);
        if (rgba) {
            for (long i = 0; i < (long)w * h; i++)
                rgba[i] = 0xFF000000u | ((Uint32)px[i * 4 + 2] << 16) |
                          ((Uint32)px[i * 4 + 1] << 8) | px[i * 4];
            tex = SDL_CreateTexture(r, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STATIC, w, h);
            if (tex) {
                SDL_UpdateTexture(tex, NULL, rgba, w * 4);
                SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_BLEND);
                SDL_SetTextureScaleMode(tex, SDL_ScaleModeNearest);
            }
            free(rgba);
        }
    }
    stbi_image_free(px);
    free(buf);

    if (c->tex) SDL_DestroyTexture(c->tex);
    free(c->shade);
    c->shade = shade; c->w = w; c->h = h; c->loaded = 1; c->tex = tex;
    return 1;
}

int cover_load_project(cover_t *c, const char *proj, SDL_Renderer *r)
{
    if (!c) return 0;
    cover_free(c);
    char path[700];
    cover_path_for(proj, path, sizeof path);
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    fclose(f);
    /* Reading and writing the same project cover.png is safe: cover_import reads it whole first. */
    return cover_import(c, path, proj, r);
}

void cover_draw(cover_t *c, ui_rect box)
{
    ui_fill(box, UI_SUNK);
    if (!c || !c->loaded || !c->tex) {
        const char *a = "Drop a PNG", *b = "here";
        ui_draw_text(box.x + (box.w - ui_text_w(a)) / 2, box.y + box.h / 2 - ui_line_h(), a, UI_MINT);
        ui_draw_text(box.x + (box.w - ui_text_w(b)) / 2, box.y + box.h / 2 + 2, b, UI_MINT_DIM);
        return;
    }
    int dw = c->w * 2, dh = c->h * 2;
    if (dw > box.w) dw = box.w;
    if (dh > box.h) dh = box.h;
    ui_tex(c->tex, ui_r(0, 0, c->w, c->h),
           ui_r(box.x + (box.w - dw) / 2, box.y + (box.h - dh) / 2, dw, dh));
}
