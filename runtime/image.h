/* Tables produced by tools/recomp.py (gen/image.c, gen/functable.c). */
#ifndef S2R_IMAGE_H
#define S2R_IMAGE_H

#include <stdint.h>
#include "cpu.h"

typedef struct {
    uint32_t base, size, offset, flags;
} ImageObject;

typedef struct {
    uint32_t addr;
    GuestFn fn;
} GuestFunc;

extern const char image_sha256[];
extern const uint64_t image_exe_fnv;       /* FNV-1a 64 of the S2.EXE file */
extern const uint32_t image_entry, image_esp, image_delta;
extern const ImageObject image_objects[];
extern const unsigned image_object_count;
extern const uint8_t image_data[];

/* 0 when unknown for this version */
extern const uint32_t game_mouse_xy;

extern const GuestFunc guest_funcs[];
extern const unsigned guest_func_count;

#endif
