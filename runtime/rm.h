/* Helpers for recompiled real-mode code (the Miles FM music drivers).
 *
 * Real-mode code addresses memory as segment * 16 + 16-bit offset; the
 * generated code adds cpu.sbase[] to every access, and segment loads set
 * the base from the paragraph value. The stack is SS:SP. */
#ifndef S2R_RM_H
#define S2R_RM_H

#include "cpu.h"

static inline void rm_load_seg(int seg, uint16_t v)
{
    cpu.sreg[seg] = v;
    cpu.sbase[seg] = (uint32_t)v << 4;
}

static inline void RPUSH16(uint16_t v) { SP -= 2; WW(cpu.sbase[SEG_SS] + SP, v); }
static inline uint16_t RPOP16(void) { uint16_t v = RW(cpu.sbase[SEG_SS] + SP); SP += 2; return v; }
static inline void RPUSH32(uint32_t v) { SP -= 4; WD(cpu.sbase[SEG_SS] + SP, v); }
static inline uint32_t RPOP32(void) { uint32_t v = RD(cpu.sbase[SEG_SS] + SP); SP += 4; return v; }

void rt_int_rm(uint32_t n);

/* Near calls push a 16-bit return offset; a mismatch on return is fatal,
 * the drivers do not play return-address tricks. */
#define RCALL(fn, ret, site) do { RPUSH16(ret); SHADOW_PUSH(ret); fn(); rt_shadow_top--; \
    if (__builtin_expect(cpu.last_ret != (uint32_t)(ret), 0)) rt_bad_ret(ret, site); } while (0)
#define RCALLI(disp, target, ret, site) do { uint16_t _t = (target); RPUSH16(ret); SHADOW_PUSH(ret); \
    disp(_t); rt_shadow_top--; \
    if (__builtin_expect(cpu.last_ret != (uint32_t)(ret), 0)) rt_bad_ret(ret, site); } while (0)
#define RRET(n) do { cpu.last_ret = RPOP16(); SP += (n); return; } while (0)

/* String instructions with 16-bit SI/DI/CX */
#define RM_STEP(sz) (cpu.df ? -(int16_t)(sz) : (int16_t)(sz))
#define RM_DEF_MOVS(SFX, RD_, WR_, SZ) \
static inline void rm_movs##SFX(uint32_t sb) { WR_(cpu.sbase[SEG_ES] + DI, RD_(sb + SI)); \
    SI += RM_STEP(SZ); DI += RM_STEP(SZ); } \
static inline void rm_rep_movs##SFX(uint32_t sb) { while (CX) { rm_movs##SFX(sb); CX--; } }
RM_DEF_MOVS(b, RB, WB, 1)
RM_DEF_MOVS(w, RW, WW, 2)
RM_DEF_MOVS(d, RD, WD, 4)

#define RM_DEF_STOS(SFX, WR_, REG, SZ) \
static inline void rm_stos##SFX(void) { WR_(cpu.sbase[SEG_ES] + DI, REG); DI += RM_STEP(SZ); } \
static inline void rm_rep_stos##SFX(void) { while (CX) { rm_stos##SFX(); CX--; } }
RM_DEF_STOS(b, WB, AL, 1)
RM_DEF_STOS(w, WW, AX, 2)
RM_DEF_STOS(d, WD, EAX, 4)

#define RM_DEF_LODS(SFX, RD_, REG, SZ) \
static inline void rm_lods##SFX(uint32_t sb) { REG = RD_(sb + SI); SI += RM_STEP(SZ); } \
static inline void rm_rep_lods##SFX(uint32_t sb) { while (CX) { rm_lods##SFX(sb); CX--; } }
RM_DEF_LODS(b, RB, AL, 1)
RM_DEF_LODS(w, RW, AX, 2)
RM_DEF_LODS(d, RD, EAX, 4)

#define RM_DEF_SCAS(SFX, RD_, REG, SZ, BITS) \
static inline void rm_scas##SFX(void) { FLAGS_SUB(REG, RD_(cpu.sbase[SEG_ES] + DI), BITS); DI += RM_STEP(SZ); } \
static inline void rm_repe_scas##SFX(void) { while (CX) { rm_scas##SFX(); CX--; if (!cpu.zf) break; } } \
static inline void rm_repne_scas##SFX(void) { while (CX) { rm_scas##SFX(); CX--; if (cpu.zf) break; } }
RM_DEF_SCAS(b, RB, AL, 1, 8)
RM_DEF_SCAS(w, RW, AX, 2, 16)

#define RM_DEF_CMPS(SFX, RD_, SZ, BITS) \
static inline void rm_cmps##SFX(uint32_t sb) { FLAGS_SUB(RD_(sb + SI), RD_(cpu.sbase[SEG_ES] + DI), BITS); \
    SI += RM_STEP(SZ); DI += RM_STEP(SZ); } \
static inline void rm_repe_cmps##SFX(uint32_t sb) { while (CX) { rm_cmps##SFX(sb); CX--; if (!cpu.zf) break; } } \
static inline void rm_repne_cmps##SFX(uint32_t sb) { while (CX) { rm_cmps##SFX(sb); CX--; if (cpu.zf) break; } }
RM_DEF_CMPS(b, RB, 1, 8)
RM_DEF_CMPS(w, RW, 2, 16)

/* A recompiled real-mode driver as embedded in the program. */
typedef struct RmDriver {
    const char *file;               /* e.g. "SBPRO2.MDI" */
    const uint8_t *image;           /* the original file */
    uint32_t size;
    uint16_t isr;                   /* int 66h dispatcher offset */
    void (*dispatch)(uint32_t off); /* run code at a driver offset */
} RmDriver;

extern const RmDriver *const rm_drivers[];
extern const unsigned rm_driver_count;

#endif
