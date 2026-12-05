/* module.h for the launcher: TinyCC compiles the generated sources and the
 * patches into memory when the program starts (docs/launcher.md), so the
 * program carries nothing derived from the game.
 *
 * Everything TinyCC reads comes with the program, under tcc/ next to it:
 * include/ (TinyCC's own headers and runtime/tcclibc), runtime/ (the
 * headers of the runtime), patches/ and lib/ (TinyCC's helper functions).
 * The game code calls the runtime and the C library through the table
 * below, which works the same on every system. */
#include <dirent.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>

#include "../third_party/tinycc/libtcc.h"
#include "host.h"
#include "mod.h"
#include "module.h"
#include "rt.h"

#define S(name) {#name, (const void *)&name},
static const struct { const char *name; const void *addr; } exports[] = {
    /* runtime */
    S(cpu) S(log_level) S(rt_irq_pending) S(rt_shadow) S(rt_shadow_top)
    S(rt_bad_jump) S(rt_bad_ret) S(rt_call) S(rt_cli) S(rt_div0) S(rt_ds_warning)
    S(rt_fallthrough) S(rt_hlt) S(rt_in8) S(rt_in16) S(rt_in32) S(rt_int) S(rt_int_rm)
    S(rt_jump) S(rt_load_seg) S(rt_log) S(rt_out8) S(rt_out16) S(rt_out32)
    S(rt_ret_mismatch) S(rt_service_irq) S(rt_special) S(rt_sti) S(rt_unimpl)
    S(rt_revision) S(rt_platform) S(rt_arch) S(fatal)
    S(mod_alloc) S(mod_log) S(mod_note_replace) S(mod_register)
    S(settings_get) S(settings_set) S(platform_base_dir) S(platform_set_fullscreen)
    S(platform_set_smooth) S(user_dir) S(dos_count) S(dos_mount) S(dos_to_host)
    S(discord_show) S(host_time_us) S(video_custom_w) S(video_custom_h) S(opt_res)
    S(desktop_w) S(desktop_h) S(input_drag_percent) S(input_game_pointer)
    S(input_key_held) S(input_mouse_buttons) S(input_take_wheel)
    /* C library, as declared in runtime/tcclibc */
    S(memcpy) S(memmove) S(memset) S(memcmp) S(strlen) S(strcmp) S(strncmp)
    S(strcpy) S(strncpy) S(strcat) S(strchr) S(strrchr) S(strstr)
    S(strcasecmp) S(strncasecmp)
    S(fopen) S(fclose) S(fprintf) S(fscanf) S(fgets) S(fputs) S(fread) S(fwrite)
    S(snprintf) S(vsnprintf) S(sscanf)
    S(malloc) S(calloc) S(realloc) S(free) S(qsort) S(abs) S(atoi) S(strtol) S(time)
    S(floor) S(ceil) S(trunc) S(nearbyint) S(fabs) S(sqrt) S(sin) S(cos) S(tan)
    S(atan2) S(exp2) S(log2) S(remainder) S(frexp) S(ldexp) S(scalbn) S(ilogb)
#ifdef FPREG_80
    S(floorl) S(ceill) S(truncl) S(nearbyintl) S(fabsl) S(sqrtl) S(sinl) S(cosl)
    S(tanl) S(atan2l) S(exp2l) S(log2l) S(remainderl) S(ldexpl) S(scalbnl) S(ilogbl)
#endif
};
#undef S

static void on_error(void *opaque, const char *msg)
{
    (void)opaque;
    WARN("tcc: %s", msg);
}

static char *read_file(const char *path, size_t *size)
{
    FILE *f = fopen(path, "rb");
    if (!f)
        return NULL;
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    char *buf = malloc((size_t)n + 1);
    if (!buf || fread(buf, 1, (size_t)n, f) != (size_t)n) {
        free(buf);
        fclose(f);
        return NULL;
    }
    buf[n] = 0;
    fclose(f);
    *size = (size_t)n;
    return buf;
}

/* gen/files.mk, which the recompiler writes for make, also says which sources
 * and which patches belong to the module: "KEY := value" lines. */
static const char *mk_value(const char *mk, const char *key, char *out, size_t outsz)
{
    size_t kl = strlen(key);
    for (const char *p = mk; *p; p = strchr(p, '\n') ? strchr(p, '\n') + 1 : p + strlen(p)) {
        if (strncmp(p, key, kl) || strncmp(p + kl, " := ", 4))
            continue;
        p += kl + 4;
        size_t n = strcspn(p, "\r\n");
        if (n >= outsz)
            fatal("gen/files.mk: %s too long", key);
        memcpy(out, p, n);
        out[n] = 0;
        return out;
    }
    out[0] = 0;
    return out;
}

static void add_file(TCCState *s, const char *path)
{
    DEBUG("tcc: compiling %s", path);
    if (tcc_add_file(s, path) < 0)
        fatal("TinyCC could not compile %s (see the messages above)", path);
}

const GameModule *module_load(const char *gen_dir)
{
    static GameModule module;
    if (!gen_dir)
        fatal("this program compiles the game when it starts: give it --gen DIR");
    uint64_t t0 = host_time_us();
    char base[1024], path[2048], mk_path[2048];
    snprintf(base, sizeof base, "%stcc", platform_base_dir());

    size_t mk_size;
    snprintf(mk_path, sizeof mk_path, "%s/files.mk", gen_dir);
    char *mk = read_file(mk_path, &mk_size);
    if (!mk)
        fatal("cannot read %s", mk_path);
    static char srcs[16384], patch_dir[512], patch_addr[512];
    mk_value(mk, "GEN_SRCS", srcs, sizeof srcs);
    mk_value(mk, "PATCH_DIR", patch_dir, sizeof patch_dir);
    mk_value(mk, "PATCH_ADDR", patch_addr, sizeof patch_addr);
    free(mk);

    TCCState *s = tcc_new();
    if (!s)
        fatal("cannot start TinyCC");
    tcc_set_error_func(s, NULL, on_error);
    tcc_set_lib_path(s, base);
    tcc_set_options(s, "-nostdinc -nostdlib -w");
    tcc_set_output_type(s, TCC_OUTPUT_MEMORY);
    snprintf(path, sizeof path, "%s/include", base);
    tcc_add_sysinclude_path(s, path);
    snprintf(path, sizeof path, "%s/runtime", base);
    tcc_add_include_path(s, path);
    tcc_add_include_path(s, gen_dir);
    if (patch_addr[0]) {
        snprintf(path, sizeof path, "%s/%s", base, patch_addr);
        tcc_add_include_path(s, path);
    }
    /* TinyCC's ARM64 assembler has no .incbin; the image comes from the file */
    tcc_define_symbol(s, "S2R_IMAGE_FILE", "1");

    /* generated sources: files.mk names them with the path make used */
    for (char *tok = strtok(srcs, " "); tok; tok = strtok(NULL, " ")) {
        const char *name = strrchr(tok, '/') ? strrchr(tok, '/') + 1 : tok;
        snprintf(path, sizeof path, "%s/%s", gen_dir, name);
        add_file(s, path);
    }
    if (patch_dir[0]) {
        char dir[1536];
        snprintf(dir, sizeof dir, "%s/%s", base, patch_dir);
        DIR *d = opendir(dir);
        if (!d)
            fatal("cannot open %s", dir);
        struct dirent *e;
        while ((e = readdir(d))) {
            size_t n = strlen(e->d_name);
            if (n > 2 && !strcmp(e->d_name + n - 2, ".c")) {
                snprintf(path, sizeof path, "%s/%s", dir, e->d_name);
                add_file(s, path);
            }
        }
        closedir(d);
    }
    snprintf(path, sizeof path, "%s/lib/builtin.c", base);
    add_file(s, path);
#ifdef __x86_64__
    /* x86-64 has no instruction for unsigned 64-bit to double or for 80-bit
     * long double to 64-bit integer, so TinyCC calls helpers for them
     * (__floatundidf, __fixxfdi); ARM64 converts in hardware */
    snprintf(path, sizeof path, "%s/lib/libtcc1.c", base);
    add_file(s, path);
#endif
    /* TinyCC's linker names the constructor table as in its runmain.c:
     * with one underscore less where C names get a leading one (macOS) */
    if (tcc_compile_string(s,
            "#ifdef __leading_underscore\n# define _(s) s\n#else\n# define _(s) _##s\n#endif\n"
            "extern void (*_(_init_array_start)[])(void);\n"
            "extern void (*_(_init_array_end)[])(void);\n"
            "void s2r_run_ctors(void)\n"
            "{ for (void (**p)(void) = _(_init_array_start); p != _(_init_array_end); p++) (*p)(); }\n") < 0)
        fatal("TinyCC could not compile the constructor call");

    for (size_t i = 0; i < sizeof exports / sizeof exports[0]; i++)
        tcc_add_symbol(s, exports[i].name, exports[i].addr);
    if (tcc_relocate(s) < 0)
        fatal("TinyCC could not link the game code (see the messages above)");

    /* the constructors that register patches and mods (mod.h) */
    void (*run_ctors)(void) = tcc_get_symbol(s, "s2r_run_ctors");
    if (!run_ctors)
        fatal("TinyCC did not link s2r_run_ctors");
    run_ctors();

    const GameModule *m = tcc_get_symbol(s, "game_module");
    if (!m)
        fatal("the generated code in %s has no game_module", gen_dir);
    module = *m;
    snprintf(path, sizeof path, "%s/image.bin", gen_dir);
    size_t image_size;
    module.data = (const uint8_t *)read_file(path, &image_size);
    if (!module.data)
        fatal("cannot read %s", path);
    /* the state stays alive: the code TinyCC made lives in it */
    INFO("compiled the game code with TinyCC in %llu ms",
         (unsigned long long)((host_time_us() - t0) / 1000));
    return &module;
}
