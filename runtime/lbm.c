/* Pictures from the player's copy of the game, for the launcher window
 * (launcher.c). The game keeps its menu backgrounds in GFX/PICS as IFF
 * "PBM " files: one byte per pixel, a 256-colour palette (CMAP), rows
 * packed with ByteRun1. Only that much of IFF is read. */
#include <stdlib.h>
#include <string.h>

#include "../recomp/recomp.h"
#include "launcher.h"
#include "rt.h"

static uint32_t be32(const uint8_t *p)
{
    return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}

static uint16_t be16(const uint8_t *p)
{
    return (uint16_t)(p[0] << 8 | p[1]);
}

uint32_t *lbm_load(const char *path, int *w, int *h)
{
    uint8_t *data;
    size_t size;
    if (!read_file(path, &data, &size))
        return NULL;
    uint32_t *argb = NULL;
    const uint8_t *bmhd = NULL, *cmap = NULL, *body = NULL;
    uint32_t cmap_len = 0, body_len = 0;
    if (size < 12 || memcmp(data, "FORM", 4) || memcmp(data + 8, "PBM ", 4))
        goto out;
    for (size_t at = 12; at + 8 <= size;) {
        uint32_t len = be32(data + at + 4);
        if (len > size - at - 8)
            break;
        const uint8_t *chunk = data + at + 8;
        if (!memcmp(data + at, "BMHD", 4) && len >= 20)
            bmhd = chunk;
        else if (!memcmp(data + at, "CMAP", 4))
            cmap = chunk, cmap_len = len;
        else if (!memcmp(data + at, "BODY", 4))
            body = chunk, body_len = len;
        at += 8 + len + (len & 1);
    }
    if (!bmhd || !cmap || !body)
        goto out;
    int width = be16(bmhd), height = be16(bmhd + 2);
    int compression = bmhd[10];
    if (width <= 0 || height <= 0 || width > 4096 || height > 4096 || bmhd[8] != 8)
        goto out;
    uint32_t pal[256] = {0};
    for (uint32_t i = 0; i < 256 && 3 * i + 2 < cmap_len; i++)
        pal[i] = 0xff000000u | (uint32_t)cmap[3 * i] << 16 | (uint32_t)cmap[3 * i + 1] << 8 | cmap[3 * i + 2];
    /* rows are stored with an even number of bytes */
    int stride = (width + 1) & ~1;
    uint8_t *row = malloc((size_t)stride);
    argb = malloc((size_t)width * height * 4);
    if (!row || !argb) {
        free(row);
        free(argb);
        argb = NULL;
        goto out;
    }
    const uint8_t *p = body, *end = body + body_len;
    for (int y = 0; y < height; y++) {
        int n = 0;
        if (compression == 1) {
            while (n < stride && p < end) {
                int c = (int8_t)*p++;
                if (c >= 0) {
                    for (int k = 0; k <= c && n < stride && p < end; k++)
                        row[n++] = *p++;
                } else if (c != -128 && p < end) {
                    uint8_t v = *p++;
                    for (int k = 0; k <= -c && n < stride; k++)
                        row[n++] = v;
                }
            }
        } else {
            while (n < stride && p < end)
                row[n++] = *p++;
        }
        memset(row + n, 0, (size_t)(stride - n));
        for (int x = 0; x < width; x++)
            argb[(size_t)y * width + x] = pal[row[x]];
    }
    free(row);
    *w = width;
    *h = height;
out:
    free(data);
    return argb;
}
