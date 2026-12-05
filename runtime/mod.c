/* Registry of the mods linked into this build, and the checks run before
 * the game starts. */
#include <stdarg.h>

#include "module.h"
#include "mod.h"

static Mod *mods, **mods_tail = &mods;

typedef struct {
    uint32_t addr;
    GuestFn fn;
    const char *file;
    int line;
} Replacement;

static Replacement repl[1024];
static unsigned nrepl;

void mod_register(Mod *m)
{
    m->next = NULL;
    *mods_tail = m;
    mods_tail = &m->next;
}

void mod_note_replace(uint32_t addr, GuestFn fn, const char *file, int line)
{
    if (nrepl == sizeof repl / sizeof repl[0])
        fatal("%s:%d: more than %u replaced functions", file, line, nrepl);
    repl[nrepl++] = (Replacement){addr, fn, file, line};
}

void mod_log(const char *fmt, ...)
{
    if (log_level < LOG_WARN)
        return;
    va_list ap;
    va_start(ap, fmt);
    fputs("[mod] ", stderr);
    vfprintf(stderr, fmt, ap);
    fputc('\n', stderr);
    va_end(ap);
}

uint32_t mod_alloc(uint32_t size)
{
    static uint32_t next = MODMEM_BASE, committed = MODMEM_BASE;
    uint32_t a = (next + 15) & ~15u;
    if (size > MODMEM_END - a)
        fatal("mod_alloc: no room for %u more bytes", size);
    if (a + size > committed) {
        uint32_t end = (a + size + 0xFFFFu) & ~0xFFFFu;
        mem_commit(committed, end - committed);
        committed = end;
    }
    next = a + size;
    return a;
}

static GuestFn table_fn(uint32_t addr)
{
    unsigned lo = 0, hi = game->func_count;
    while (lo < hi) {
        unsigned mid = (lo + hi) / 2;
        if (game->funcs[mid].addr < addr)
            lo = mid + 1;
        else
            hi = mid;
    }
    return lo < game->func_count && game->funcs[lo].addr == addr ? game->funcs[lo].fn : NULL;
}

void mods_start(void)
{
    for (unsigned i = 0; i < nrepl; i++) {
        const Replacement *r = &repl[i];
        GuestFn t = table_fn(r->addr);
        if (!t)
            fatal("%s:%d: no game function starts at %#x (see gen/funcs.h)", r->file, r->line, r->addr);
        /* A short address such as MOD_REPLACE(490c75) names a function
         * that nothing calls. */
        if (t != r->fn)
            fatal("%s:%d: the replacement for %#x is not linked in; write the address "
                  "with 8 digits: MOD_REPLACE(%08x)", r->file, r->line, r->addr, r->addr);
    }
    for (Mod *m = mods; m; m = m->next) {
        INFO("mod %s", m->name);
        if (m->init)
            m->init();
    }
}
