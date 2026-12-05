/* Types of the tables tools/recomp.py writes into gen/, and the arrays the
 * generated files share. The runtime reaches them through GameModule
 * (module.h). */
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

extern const uint8_t image_data[];      /* gen/imagedata.S */
extern const GuestFunc guest_funcs[];   /* gen/functable.c */

#endif
