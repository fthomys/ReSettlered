/* x87 FPU model for translated code. The host long double is the same
 * 80-bit extended format as the guest, so precision is identical. */
#ifndef S2R_FPU_H
#define S2R_FPU_H

#include <math.h>

#define ST(i) cpu.st[(cpu.ftop + (i)) & 7]

#define FSW_C0 0x0100
#define FSW_C1 0x0200
#define FSW_C2 0x0400
#define FSW_C3 0x4000

static inline void FPUSH(long double v) { cpu.ftop = (cpu.ftop - 1) & 7; cpu.st[cpu.ftop] = v; }
static inline void FPOP(void) { cpu.ftop = (cpu.ftop + 1) & 7; }

static inline long double FLD32(uint32_t a) { return (long double)*(f32u *)(MEM + a); }
static inline long double FLD64(uint32_t a) { return (long double)*(f64u *)(MEM + a); }
static inline long double FLD80(uint32_t a) { long double v = 0; memcpy(&v, MEM + a, 10); return v; }
static inline void FST32(uint32_t a, long double v) { *(f32u *)(MEM + a) = (float)v; }
static inline void FST64(uint32_t a, long double v) { *(f64u *)(MEM + a) = (double)v; }
static inline void FST80(uint32_t a, long double v) { memcpy(MEM + a, &v, 10); }

static inline long double FROUND(long double v) {
    switch ((cpu.fcw >> 10) & 3) {
    case 0: return nearbyintl(v);
    case 1: return floorl(v);
    case 2: return ceill(v);
    default: return truncl(v);
    }
}
static inline int16_t FIST16(long double v) {
    v = FROUND(v);
    return (v >= -32768.0L && v <= 32767.0L) ? (int16_t)v : (int16_t)0x8000;
}
static inline int32_t FIST32(long double v) {
    v = FROUND(v);
    return (v >= -2147483648.0L && v <= 2147483647.0L) ? (int32_t)v : (int32_t)0x80000000u;
}
static inline int64_t FIST64(long double v) {
    v = FROUND(v);
    return (v >= -9223372036854775808.0L && v < 9223372036854775808.0L) ? (int64_t)v
                                                                        : (int64_t)0x8000000000000000ull;
}

static inline void FCOM(long double a, long double b) {
    cpu.fsw &= ~(FSW_C0 | FSW_C1 | FSW_C2 | FSW_C3);
    if (isnan(a) || isnan(b)) cpu.fsw |= FSW_C0 | FSW_C2 | FSW_C3;
    else if (a < b) cpu.fsw |= FSW_C0;
    else if (a == b) cpu.fsw |= FSW_C3;
}
/* fcomi-style: compare straight into EFLAGS */
static inline void FCOMI(long double a, long double b) {
    cpu.of = cpu.sf = cpu.af = 0;
    if (isnan(a) || isnan(b)) { cpu.zf = cpu.pf = cpu.cf = 1; }
    else { cpu.zf = a == b; cpu.pf = 0; cpu.cf = a < b; }
}
static inline uint16_t FSTSW(void) { return (cpu.fsw & ~0x3800) | ((cpu.ftop & 7) << 11); }

static inline void FXAM(void) {
    long double v = ST(0);
    cpu.fsw &= ~(FSW_C0 | FSW_C1 | FSW_C2 | FSW_C3);
    if (signbit(v)) cpu.fsw |= FSW_C1;
    if (isnan(v)) cpu.fsw |= FSW_C0;
    else if (isinf(v)) cpu.fsw |= FSW_C0 | FSW_C2;
    else if (v == 0) cpu.fsw |= FSW_C3;
    else if (fpclassify(v) == FP_SUBNORMAL) cpu.fsw |= FSW_C2 | FSW_C3;
    else cpu.fsw |= FSW_C2;
}

static inline void FPREM(void) {
    long double a = ST(0), b = ST(1);
    long double q = truncl(a / b);
    ST(0) = a - q * b;
    cpu.fsw &= ~(FSW_C0 | FSW_C1 | FSW_C2 | FSW_C3);
    long long iq = (long long)fabsl(q);
    if (iq & 1) cpu.fsw |= FSW_C1;
    if (iq & 2) cpu.fsw |= FSW_C3;
    if (iq & 4) cpu.fsw |= FSW_C0;
}

static inline void FNINIT(void) {
    cpu.fcw = 0x037F; cpu.fsw = 0; cpu.ftw = 0xFFFF; cpu.ftop = 0;
}

/* fnstenv/fnsave layouts (32-bit protected mode) */
static inline void FNSTENV(uint32_t a) {
    WD(a + 0, cpu.fcw); WD(a + 4, FSTSW()); WD(a + 8, cpu.ftw);
    WD(a + 12, 0); WD(a + 16, 0); WD(a + 20, 0); WD(a + 24, 0);
}
static inline void FLDENV(uint32_t a) {
    cpu.fcw = RW(a + 0); cpu.fsw = RW(a + 4); cpu.ftop = (cpu.fsw >> 11) & 7; cpu.ftw = RW(a + 8);
}
static inline void FNSAVE(uint32_t a) {
    FNSTENV(a);
    for (int i = 0; i < 8; i++) FST80(a + 28 + 10 * i, ST(i));
    FNINIT();
}
static inline void FRSTOR(uint32_t a) {
    FLDENV(a);
    for (int i = 0; i < 8; i++) ST(i) = FLD80(a + 28 + 10 * i);
}

#endif
