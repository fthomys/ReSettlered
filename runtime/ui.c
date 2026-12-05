/* The launcher window's drawing kit; see ui.h.
 *
 * The fonts come with the program (third_party/crimsontext and
 * unifrakturcook, built into it by tools/bin2c.c). stb_truetype renders
 * their glyphs into one texture at the screen's pixel size; the window
 * draws text as quads cut from it. */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "../third_party/stb/stb_truetype.h"
#include "icon.h"
#include "rt.h"
#include "ui.h"

extern const unsigned char font_crimson_regular[], font_crimson_semibold[], font_unifraktur[];

/* Latin-1, and the few characters beyond it that German and English text
 * uses: typographic quotes, the ellipsis, the euro sign, a bullet */
static const int extras[] = {0x2018, 0x2019, 0x201a, 0x201c, 0x201d, 0x201e, 0x2026, 0x20ac, 0x2022};
#define NEXTRA ((int)(sizeof extras / sizeof extras[0]))
#define NGLYPHS (95 + 96 + NEXTRA)

typedef struct {
    const unsigned char *ttf;
    float size;                 /* em size, design pixels */
    stbtt_fontinfo info;
    float k;                    /* font units to screen pixels */
    float ascent, line;         /* screen pixels */
    stbtt_packedchar chars[NGLYPHS];
} Font;

static Font fonts[FONT_COUNT] = {
    [FONT_BODY] = {font_crimson_regular, 19},
    [FONT_SMALL] = {font_crimson_regular, 15},
    [FONT_BUTTON] = {font_crimson_semibold, 19},
    [FONT_HEADING] = {font_crimson_semibold, 28},
    [FONT_TITLE] = {font_unifraktur, 58},
};

static SDL_Window *window;
static SDL_Renderer *renderer;
static SDL_Texture *atlas, *logo;
static int atlas_size;
static float scale = 1, ox, oy;   /* screen pixels per design pixel, and the margin */
static SDL_Cursor *hand_cursor, *arrow_cursor;
static bool hand_shown;

/* input since the last frame, in design pixels */
static float mouse_x = -1, mouse_y = -1;
static bool held;                 /* left button down */
static float down_x, down_y;      /* where it went down */
static bool released;
static float up_x, up_y;
static SDL_Keycode keys[16];
static int nkeys;
/* Keyboard focus: buttons count in the order they are drawn. The ring is
 * shown once Tab was pressed and hidden again by the mouse. */
static int focus = -1, activated = -1;
static bool show_focus;
static int nbuttons, last_nbuttons;
static bool over_button;

/* text quads, sent to the renderer in batches */
#define MAXQUADS 1024
static SDL_Vertex verts[MAXQUADS * 4];
static int indices[MAXQUADS * 6];
static int nquads;

static SDL_FColor fcolor(UiColor c)
{
    return (SDL_FColor){c.r / 255.f, c.g / 255.f, c.b / 255.f, c.a / 255.f};
}

static UiColor mix(UiColor a, UiColor b, float t)
{
    t = t < 0 ? 0 : t > 1 ? 1 : t;
    return (UiColor){(uint8_t)(a.r + (b.r - a.r) * t), (uint8_t)(a.g + (b.g - a.g) * t),
                     (uint8_t)(a.b + (b.b - a.b) * t), (uint8_t)(a.a + (b.a - a.a) * t)};
}

static void flush(void)
{
    if (nquads)
        SDL_RenderGeometry(renderer, atlas, verts, nquads * 4, indices, nquads * 6);
    nquads = 0;
}

/* Packs every font at the current scale, trying larger textures until
 * all glyphs fit. */
static bool pack_fonts(void)
{
    for (int size = 512; size <= 4096; size *= 2) {
        unsigned char *alpha = calloc((size_t)size, (size_t)size);
        stbtt_pack_context pc;
        if (!alpha || !stbtt_PackBegin(&pc, alpha, size, size, 0, 1, NULL)) {
            free(alpha);
            return false;
        }
        bool fits = true;
        for (int f = 0; f < FONT_COUNT && fits; f++) {
            Font *ft = &fonts[f];
            float px = ft->size * scale;
            stbtt_InitFont(&ft->info, ft->ttf, stbtt_GetFontOffsetForIndex(ft->ttf, 0));
            ft->k = stbtt_ScaleForMappingEmToPixels(&ft->info, px);
            int asc, desc, gap;
            stbtt_GetFontVMetrics(&ft->info, &asc, &desc, &gap);
            ft->ascent = asc * ft->k;
            ft->line = (asc - desc + gap) * ft->k;
            /* small text gets horizontal oversampling, which places
             * glyphs at fractions of a pixel */
            stbtt_PackSetOversampling(&pc, px < 40 ? 2 : 1, 1);
            stbtt_pack_range ranges[3] = {
                {.font_size = STBTT_POINT_SIZE(px), .first_unicode_codepoint_in_range = 32,
                 .num_chars = 95, .chardata_for_range = ft->chars},
                {.font_size = STBTT_POINT_SIZE(px), .first_unicode_codepoint_in_range = 160,
                 .num_chars = 96, .chardata_for_range = ft->chars + 95},
                {.font_size = STBTT_POINT_SIZE(px), .array_of_unicode_codepoints = (int *)extras,
                 .num_chars = NEXTRA, .chardata_for_range = ft->chars + 191},
            };
            fits = stbtt_PackFontRanges(&pc, ft->ttf, 0, ranges, 3);
        }
        stbtt_PackEnd(&pc);
        if (!fits) {
            free(alpha);
            continue;
        }
        uint8_t *rgba = malloc((size_t)size * size * 4);
        if (!rgba) {
            free(alpha);
            return false;
        }
        for (size_t i = 0; i < (size_t)size * size; i++) {
            rgba[4 * i] = rgba[4 * i + 1] = rgba[4 * i + 2] = 255;
            rgba[4 * i + 3] = alpha[i];
        }
        free(alpha);
        if (atlas)
            SDL_DestroyTexture(atlas);
        atlas = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, size, size);
        if (atlas) {
            SDL_UpdateTexture(atlas, NULL, rgba, size * 4);
            SDL_SetTextureBlendMode(atlas, SDL_BLENDMODE_BLEND);
            SDL_SetTextureScaleMode(atlas, SDL_SCALEMODE_LINEAR);
        }
        free(rgba);
        atlas_size = size;
        return atlas != NULL;
    }
    return false;
}

/* The scale follows the window's size in pixels: the design fits in, in
 * the middle, should a window manager have made the window another shape. */
static void rescale(void)
{
    int pw, ph;
    SDL_GetWindowSizeInPixels(window, &pw, &ph);
    float s = SDL_min((float)pw / UI_W, (float)ph / UI_H);
    if (s <= 0)
        return;
    ox = floorf((pw - UI_W * s) / 2);
    oy = floorf((ph - UI_H * s) / 2);
    if (s == scale && atlas)
        return;
    scale = s;
    if (!pack_fonts())
        fatal("cannot prepare the launcher's fonts");
}

bool ui_open(const char *title)
{
    SDL_SetHint(SDL_HINT_APP_NAME, "ReSettlered");
    /* the name of the desktop file (packaging/linux), so desktops find
     * the icon and group the windows */
    SDL_SetHint(SDL_HINT_APP_ID, "resettlered");
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS)) {
        WARN("SDL_Init: %s", SDL_GetError());
        return false;
    }
    /* The size in the system's units: on Windows and X11 those are
     * pixels, so the design grows with the display's scale setting; on
     * macOS and Wayland the pixel density does it. */
    float cs = SDL_GetDisplayContentScale(SDL_GetPrimaryDisplay());
    if (cs <= 0)
        cs = 1;
    window = SDL_CreateWindow(title, (int)(UI_W * cs), (int)(UI_H * cs),
                              SDL_WINDOW_HIGH_PIXEL_DENSITY | SDL_WINDOW_HIDDEN);
    if (!window) {
        WARN("SDL_CreateWindow: %s", SDL_GetError());
        return false;
    }
    platform_set_icon(window);
    renderer = SDL_CreateRenderer(window, NULL);
    if (!renderer) {
        WARN("SDL_CreateRenderer: %s", SDL_GetError());
        return false;
    }
    SDL_SetRenderVSync(renderer, 1);
    for (int q = 0; q < MAXQUADS; q++) {
        static const int corner[6] = {0, 1, 2, 1, 3, 2};
        for (int i = 0; i < 6; i++)
            indices[q * 6 + i] = q * 4 + corner[i];
    }
    const IconImage *im = &icon_images[0];
    logo = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, im->w, im->h);
    if (logo) {
        SDL_UpdateTexture(logo, NULL, im->rgba, im->w * 4);
        SDL_SetTextureBlendMode(logo, SDL_BLENDMODE_BLEND);
        SDL_SetTextureScaleMode(logo, SDL_SCALEMODE_LINEAR);
    }
    hand_cursor = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_POINTER);
    arrow_cursor = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_DEFAULT);
    rescale();
    SDL_ShowWindow(window);
    return true;
}

void ui_close(void)
{
    if (renderer)
        SDL_DestroyRenderer(renderer);
    if (window)
        SDL_DestroyWindow(window);
    renderer = NULL;
    window = NULL;
    atlas = logo = NULL;
}

SDL_Window *ui_window(void)
{
    return window;
}

static void to_design(float wx, float wy, float *x, float *y)
{
    float d = SDL_GetWindowPixelDensity(window);
    *x = (wx * d - ox) / scale;
    *y = (wy * d - oy) / scale;
}

void ui_event(const SDL_Event *e)
{
    switch (e->type) {
    case SDL_EVENT_MOUSE_MOTION:
        to_design(e->motion.x, e->motion.y, &mouse_x, &mouse_y);
        break;
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
        if (e->button.button == SDL_BUTTON_LEFT) {
            to_design(e->button.x, e->button.y, &down_x, &down_y);
            mouse_x = down_x;
            mouse_y = down_y;
            held = true;
            show_focus = false;
        }
        break;
    case SDL_EVENT_MOUSE_BUTTON_UP:
        if (e->button.button == SDL_BUTTON_LEFT && held) {
            to_design(e->button.x, e->button.y, &up_x, &up_y);
            held = false;
            released = true;
        }
        break;
    case SDL_EVENT_WINDOW_MOUSE_LEAVE:
        mouse_x = mouse_y = -1;
        break;
    case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
    case SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED:
        rescale();
        break;
    case SDL_EVENT_KEY_DOWN: {
        SDL_Keycode k = e->key.key;
        if (k == SDLK_TAB && last_nbuttons > 0) {
            bool back = e->key.mod & SDL_KMOD_SHIFT;
            if (!show_focus && focus >= 0)
                ;                           /* show where it is first */
            else if (focus < 0)
                focus = back ? last_nbuttons - 1 : 0;
            else
                focus = (focus + (back ? last_nbuttons - 1 : 1)) % last_nbuttons;
            show_focus = true;
        } else if ((k == SDLK_RETURN || k == SDLK_KP_ENTER || k == SDLK_SPACE) && show_focus && focus >= 0) {
            activated = focus;
        } else if (nkeys < (int)(sizeof keys / sizeof keys[0])) {
            keys[nkeys++] = k;
        }
        break;
    }
    }
}

void ui_click(float x, float y)
{
    mouse_x = down_x = up_x = x;
    mouse_y = down_y = up_y = y;
    released = true;
}

void ui_press(SDL_Keycode k)
{
    SDL_Event e = {.type = SDL_EVENT_KEY_DOWN};
    e.key.key = k;
    ui_event(&e);
}

static char shot_path[1100];

void ui_shot(const char *path)
{
    snprintf(shot_path, sizeof shot_path, "%s", path);
}

bool png_write(const char *path, const uint32_t *argb, int w, int h);

static void save_shot(void)
{
    SDL_Surface *s = SDL_RenderReadPixels(renderer, NULL);
    SDL_Surface *c = s ? SDL_ConvertSurface(s, SDL_PIXELFORMAT_ARGB8888) : NULL;
    if (c && c->pitch == c->w * 4 && png_write(shot_path, c->pixels, c->w, c->h))
        INFO("screenshot %s", shot_path);
    else
        WARN("cannot save the screenshot %s: %s", shot_path, SDL_GetError());
    SDL_DestroySurface(c);
    SDL_DestroySurface(s);
    shot_path[0] = 0;
}

bool ui_key(SDL_Keycode k)
{
    for (int i = 0; i < nkeys; i++)
        if (keys[i] == k)
            return true;
    return false;
}

/* design rectangle to screen pixels, with edges on whole pixels */
static SDL_FRect rect(float x, float y, float w, float h)
{
    float x0 = roundf(ox + x * scale), y0 = roundf(oy + y * scale);
    float x1 = roundf(ox + (x + w) * scale), y1 = roundf(oy + (y + h) * scale);
    return (SDL_FRect){x0, y0, x1 - x0, y1 - y0};
}

static SDL_FRect inset(SDL_FRect r, float d)
{
    return (SDL_FRect){r.x + d, r.y + d, r.w - 2 * d, r.h - 2 * d};
}

static void fill(SDL_FRect r, UiColor c)
{
    SDL_SetRenderDrawColor(renderer, c.r, c.g, c.b, c.a);
    SDL_RenderFillRect(renderer, &r);
}

static void gradient(SDL_FRect r, UiColor top, UiColor bottom)
{
    SDL_FColor t = fcolor(top), b = fcolor(bottom);
    SDL_Vertex v[4] = {
        {{r.x, r.y}, t, {0, 0}}, {{r.x + r.w, r.y}, t, {0, 0}},
        {{r.x, r.y + r.h}, b, {0, 0}}, {{r.x + r.w, r.y + r.h}, b, {0, 0}},
    };
    SDL_RenderGeometry(renderer, NULL, v, 4, indices, 6);
}

/* Raised (light top and left) or sunken, as the game draws its buttons
 * and frames: t pixels of edge inside r. */
static void bevel(SDL_FRect r, float t, UiColor light, UiColor dark)
{
    fill((SDL_FRect){r.x, r.y, r.w, t}, light);
    fill((SDL_FRect){r.x, r.y, t, r.h}, light);
    fill((SDL_FRect){r.x, r.y + r.h - t, r.w, t}, dark);
    fill((SDL_FRect){r.x + r.w - t, r.y + t, t, r.h - t}, dark);
}

static int utf8_next(const char **p)
{
    const unsigned char *s = (const unsigned char *)*p;
    int c = s[0];
    int n = c < 0x80 ? 0 : c < 0xe0 ? 1 : c < 0xf0 ? 2 : 3;
    if (n)
        c &= 0x3f >> n;
    for (int i = 1; i <= n; i++) {
        if ((s[i] & 0xc0) != 0x80) {
            *p = (const char *)s + i;
            return 0xfffd;
        }
        c = c << 6 | (s[i] & 0x3f);
    }
    *p = (const char *)s + 1 + n;
    return c;
}

static int glyph(int cp)
{
    if (cp >= 32 && cp < 127)
        return cp - 32;
    if (cp >= 160 && cp < 256)
        return 95 + cp - 160;
    for (int i = 0; i < NEXTRA; i++)
        if (extras[i] == cp)
            return 191 + i;
    return '?' - 32;
}

/* One line of text from x (screen pixels) on the baseline base, coloured
 * from c0 at g0 to c1 at g0 + gh. Returns the width in screen pixels;
 * draws nothing when draw is false. */
static float run(Font *ft, float x, float base, UiColor c0, UiColor c1, float g0, float gh,
                 const char *s, bool draw)
{
    float xpos = x, ypos = base;
    int prev = 0;
    while (*s) {
        int cp = utf8_next(&s);
        if (cp == '\n')
            break;
        int g = glyph(cp);
        if (g == '?' - 32)
            cp = '?';
        if (prev)
            xpos += stbtt_GetCodepointKernAdvance(&ft->info, prev, cp) * ft->k;
        prev = cp;
        stbtt_aligned_quad q;
        stbtt_GetPackedQuad(ft->chars, atlas_size, atlas_size, g, &xpos, &ypos, &q, 0);
        if (!draw || q.x1 <= q.x0)
            continue;
        if (nquads == MAXQUADS)
            flush();
        SDL_FColor top = fcolor(mix(c0, c1, (q.y0 - g0) / gh));
        SDL_FColor bottom = fcolor(mix(c0, c1, (q.y1 - g0) / gh));
        SDL_Vertex *v = &verts[nquads++ * 4];
        v[0] = (SDL_Vertex){{q.x0, q.y0}, top, {q.s0, q.t0}};
        v[1] = (SDL_Vertex){{q.x1, q.y0}, top, {q.s1, q.t0}};
        v[2] = (SDL_Vertex){{q.x0, q.y1}, bottom, {q.s0, q.t1}};
        v[3] = (SDL_Vertex){{q.x1, q.y1}, bottom, {q.s1, q.t1}};
    }
    if (draw)
        flush();
    return xpos - x;
}

float ui_text(UiFont f, float x, float y, UiColor c, const char *s)
{
    Font *ft = &fonts[f];
    float base = roundf(oy + y * scale + ft->ascent);
    return run(ft, ox + x * scale, base, c, c, 0, 1, s, true) / scale;
}

float ui_text_width(UiFont f, const char *s)
{
    return run(&fonts[f], 0, 0, UI_TEXT, UI_TEXT, 0, 1, s, false) / scale;
}

float ui_line_height(UiFont f)
{
    return fonts[f].line / scale;
}

void ui_title(float x, float y, const char *s)
{
    Font *ft = &fonts[FONT_TITLE];
    float top = roundf(oy + y * scale), base = roundf(top + ft->ascent);
    float sh = SDL_max(1.f, roundf(2 * scale));
    UiColor shadow = {0x34, 0x18, 0x04, 0xff};
    run(ft, ox + x * scale + sh, base + sh, shadow, shadow, 0, 1, s, true);
    /* the logo's light gold at the top of the letters, its orange below */
    run(ft, ox + x * scale, base, (UiColor){0xff, 0xe7, 0x72, 0xff}, (UiColor){0xd8, 0x7a, 0x10, 0xff},
        base - ft->ascent * 0.62f, ft->ascent * 0.68f, s, true);
}

/* Breaks s into lines of at most w design pixels and draws them, or only
 * counts them. Words longer than a line (paths) break anywhere. */
static float paragraph(UiFont f, float x, float y, float w, UiColor c, const char *s, bool draw)
{
    float lh = ui_line_height(f), cy = y;
    char line[1024] = "";
    size_t len = 0;
    for (;;) {
        size_t n = strcspn(s, " \n");
        char cand[1024];
        snprintf(cand, sizeof cand, "%s%s%.*s", line, len ? " " : "", (int)n, s);
        if (!len || ui_text_width(f, cand) <= w) {
            snprintf(line, sizeof line, "%s", cand);
        } else {
            if (draw)
                ui_text(f, x, cy, c, line);
            cy += lh;
            snprintf(line, sizeof line, "%.*s", (int)n, s);
        }
        len = strlen(line);
        /* a word wider than the line: as much as fits, then the rest */
        while (ui_text_width(f, line) > w && len > 1) {
            size_t cut = len;
            char head[1024];
            do {
                do
                    cut--;
                while (cut > 1 && (line[cut] & 0xc0) == 0x80);
                snprintf(head, sizeof head, "%.*s", (int)cut, line);
            } while (cut > 1 && ui_text_width(f, head) > w);
            if (draw)
                ui_text(f, x, cy, c, head);
            cy += lh;
            memmove(line, line + cut, len - cut + 1);
            len = strlen(line);
        }
        s += n;
        if (*s == '\n' || !*s) {
            if (draw && len)
                ui_text(f, x, cy, c, line);
            cy += lh;
            line[0] = 0;
            len = 0;
            if (!*s)
                break;
        }
        s++;
    }
    return cy - y;
}

float ui_paragraph(UiFont f, float x, float y, float w, UiColor c, const char *s)
{
    return paragraph(f, x, y, w, c, s, true);
}

float ui_paragraph_height(UiFont f, float w, const char *s)
{
    return paragraph(f, 0, 0, w, UI_TEXT, s, false);
}

void ui_logo(float x, float y, float size)
{
    if (!logo)
        return;
    SDL_FRect r = rect(x, y, size, size);
    SDL_RenderTexture(renderer, logo, NULL, &r);
}

bool ui_button(float x, float y, float w, float h, const char *label, UiButtonStyle style)
{
    int id = nbuttons++;
#define IN(px, py) ((px) >= x && (px) < x + w && (py) >= y && (py) < y + h)
    bool hover = IN(mouse_x, mouse_y);
    bool pressed = held && hover && IN(down_x, down_y);
    bool hit = (released && IN(down_x, down_y) && IN(up_x, up_y)) || activated == id;
#undef IN
    if (hover)
        over_button = true;

    /* the game's button: a grey line, a light and a dark edge, a dark
     * face, gold letters; pressed, the edges swap */
    static const UiColor face[2][2][2] = {
        [BUTTON_GREEN] = {{{0x0f, 0x3d, 0x1c, 0xff}, {0x00, 0x18, 0x20, 0xff}},
                          {{0x1e, 0x55, 0x28, 0xff}, {0x04, 0x2c, 0x20, 0xff}}},
        [BUTTON_RED] = {{{0x82, 0x24, 0x1c, 0xff}, {0x59, 0x0c, 0x04, 0xff}},
                        {{0x9c, 0x3c, 0x2e, 0xff}, {0x6d, 0x18, 0x0c, 0xff}}},
    };
    UiColor line = {0x5d, 0x61, 0x6d, 0xff}, light = {0xae, 0xae, 0x96, 0xff}, dark = {0, 0, 0, 0xff};
    SDL_FRect r = rect(x, y, w, h);
    float b = SDL_max(1.f, roundf(scale)), e = SDL_max(1.f, roundf(2 * scale));
    fill(r, line);
    SDL_FRect in = inset(r, b);
    if (pressed)
        bevel(in, e, dark, light);
    else
        bevel(in, e, light, dark);
    const UiColor *c = face[style][hover];
    gradient(inset(in, e), c[0], c[1]);

    Font *ft = &fonts[FONT_BUTTON];
    float tw = run(ft, 0, 0, UI_TEXT, UI_TEXT, 0, 1, label, false);
    float push = pressed ? b : 0;
    float tx = roundf(r.x + (r.w - tw) / 2 + push);
    float base = roundf(r.y + r.h / 2 + ft->size * scale * 0.33f + push);
    run(ft, tx + b, base + b, dark, dark, 0, 1, label, true);
    /* the game's letters run from yellow at the top to orange below */
    run(ft, tx, base, (UiColor){0xff, 0xff, 0x00, 0xff}, (UiColor){0xff, 0xbe, 0x30, 0xff},
        base - ft->size * scale * 0.7f, ft->size * scale * 0.75f, label, true);

    if (show_focus && focus == id) {
        SDL_FRect ring = inset(r, -3 * b);
        UiColor gold = UI_GOLD;
        bevel(ring, b, gold, gold);
    }
    return hit;
}

void ui_progress(float x, float y, float w, float h, float fraction)
{
    SDL_FRect r = rect(x, y, w, h);
    float b = SDL_max(1.f, roundf(scale)), e = SDL_max(1.f, roundf(2 * scale));
    bevel(r, b, (UiColor){0x5d, 0x61, 0x6d, 0xff}, (UiColor){0x5d, 0x61, 0x6d, 0xff});
    SDL_FRect in = inset(r, b);
    bevel(in, e, (UiColor){0, 0, 0, 0xff}, (UiColor){0x3c, 0x3c, 0x45, 0xff});
    SDL_FRect track = inset(in, e);
    fill(track, (UiColor){0x0d, 0x11, 0x14, 0xff});
    SDL_FRect bar = track;
    if (fraction >= 0) {
        bar.w = roundf(track.w * SDL_min(fraction, 1.f));
    } else {
        /* no end known: a piece of bar swings from side to side */
        float t = SDL_GetTicks() / 1000.f;
        bar.w = roundf(track.w * 0.25f);
        bar.x = roundf(track.x + (track.w - bar.w) * (0.5f - 0.5f * cosf(t * 2.5f)));
    }
    if (bar.w > 0)
        gradient(bar, (UiColor){0xff, 0xdb, 0x14, 0xff}, (UiColor){0xc4, 0x6a, 0x0c, 0xff});
}

void ui_begin(void)
{
    int pw, ph;
    SDL_GetWindowSizeInPixels(window, &pw, &ph);
    nbuttons = 0;
    over_button = false;
    /* the game's grey sky, darker, so the text stands out */
    gradient((SDL_FRect){0, 0, (float)pw, (float)ph}, (UiColor){0x2c, 0x2c, 0x34, 0xff},
             (UiColor){0x15, 0x15, 0x1a, 0xff});
}

void ui_end(void)
{
    flush();
    if (shot_path[0])
        save_shot();
    SDL_RenderPresent(renderer);
    if (over_button != hand_shown) {
        SDL_SetCursor(over_button ? hand_cursor : arrow_cursor);
        hand_shown = over_button;
    }
    if (nbuttons != last_nbuttons)
        focus = -1;               /* another page */
    last_nbuttons = nbuttons;
    released = false;
    activated = -1;
    nkeys = 0;
}
