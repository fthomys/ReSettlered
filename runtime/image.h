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

/* What the game writes and the runtime keeps in the player's data folder
 * (config "user_data", runtime/userdata.c): the folder's name for this
 * version, the game's save directory and where a new one is filled from,
 * and single files. Empty strings and lists when not configured. */
extern const char image_user_dir[], image_save_dir[];
extern const char *const image_save_from[], *const image_user_files[];

extern const GuestFunc guest_funcs[];
extern const unsigned guest_func_count;

#endif
