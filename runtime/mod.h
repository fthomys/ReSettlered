/* Interface for mods: C files in mods/<name>/ that are linked into the
 * game and replace or wrap recompiled game functions. Guide: mods/README.md.
 *
 * A game function is named after its address, f_<8 hex digits>, and keeps
 * the game's conventions: Watcom passes the first arguments in EAX, EDX,
 * EBX and ECX, further ones on the stack, and returns in EAX. Registers
 * and guest memory are accessed with the macros from cpu.h (EAX, DX, RD,
 * WD, ...). */
#ifndef S2R_MOD_H
#define S2R_MOD_H

#include "cpu.h"
#include "rt.h"

typedef struct Mod {
    const char *name;
    void (*init)(void);     /* game loaded, not started yet; may be NULL */
    struct Mod *next;
} Mod;

void mod_register(Mod *m);
void mod_note_replace(uint32_t addr, GuestFn fn, const char *file, int line);
void mod_log(const char *fmt, ...) __attribute__((format(printf, 1, 2)));

/* Guest memory for objects a mod hands to the game. It is never freed and
 * must not reach the game's own free(). Returns a guest address. */
uint32_t mod_alloc(uint32_t size);

/* Once per mod: MOD("name", init function or NULL); */
#define MOD(name_, init_) \
    static Mod mod_self_ = {name_, init_, 0}; \
    __attribute__((constructor)) static void mod_self_register_(void) { mod_register(&mod_self_); }

/* Replace the game function at an address, given as 8 hex digits without
 * 0x: MOD_REPLACE(00490c75) { ... }. The replacement ends with
 * MOD_ORIGINAL or MOD_RETURN, which return to the game's caller.
 *
 * The address may also be a macro that stands for the 8 digits, as in
 * patches/s2/<version>/addr.h; each macro below hands its argument to a
 * second one so that the name is replaced before the digits are pasted
 * into a function name. */
#define MOD_REPLACE(addr) MOD_REPLACE_(addr)
#define MOD_REPLACE_(addr) \
    void f_##addr(void); \
    void f_##addr##_orig(void); \
    __attribute__((constructor)) static void mod_note_##addr(void) \
    { mod_note_replace(0x##addr##u, f_##addr, __FILE__, __LINE__); } \
    void f_##addr(void)

/* Run the original function with the current registers and stack. C code
 * after it still runs; the game sees the original's return. */
#define MOD_ORIGINAL(addr) MOD_ORIGINAL_(addr)
#define MOD_ORIGINAL_(addr) f_##addr##_orig()

/* Return to the caller without running the original. n is the number of
 * bytes of stack arguments the function removes (with Watcom's register
 * convention the callee removes its stack arguments; 0 if it has none). */
#define MOD_RETURN(n) RET(n)

/* Stack argument i, counted after the register arguments; valid while
 * nothing else has been pushed. */
#define MOD_STACK_ARG(i) RD(ESP + 4 + 4 * (i))

/* Call a game function from a mod: arguments in registers, stack
 * arguments pushed with PUSH32 beforehand. */
#define MOD_CALL_RET 0xFFFE0000u
#define MOD_CALL(addr) MOD_CALL_(addr)
#define MOD_CALL_(addr) do { void f_##addr(void); \
    PUSH32(MOD_CALL_RET); SHADOW_PUSH(MOD_CALL_RET); f_##addr(); rt_shadow_top--; \
    if (cpu.last_ret != MOD_CALL_RET) \
        fatal("game function %#x called from a mod did not return normally", 0x##addr##u); \
} while (0)

#endif
