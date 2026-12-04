/* The menu hooks of menu.h. See there for why this file exists.
 *
 * Every hook runs with the registers of the replaced function saved and
 * restored around it, so a hook may call game functions freely. */
#include <string.h>

#include "menu.h"

#define FONTS   0x618b2cu   /* font objects by number */
#define STYLES  0x5fc702u   /* 34 bytes per text style, font number first */

static MenuHook *hooks;
static uint32_t rect, measure;

void menu_hook(MenuHook *h)
{
    h->next = hooks;
    hooks = h;
}

static void init(void)
{
    rect = mod_alloc(8);
    measure = mod_alloc(0x18);
}

MOD("menu", init);

uint32_t menu_string(const char *s, uint32_t size)
{
    uint32_t a = mod_alloc(size);
    menu_set_string(a, size, s);
    return a;
}

void menu_set_string(uint32_t str, uint32_t size, const char *s)
{
    size_t n = strlen(s);
    if (n >= size)
        n = size - 1;
    memcpy(MEM + str, s, n);
    WB(str + (uint32_t)n, 0);
}

/* 0x44fa70 builds a text widget from a string (it keeps a copy) inside
 * the rectangle EDX; 0x46101f adds a widget to a page. */
void menu_add_text(uint32_t page, int x, int y, int w, int h, int style, uint32_t str)
{
    WW(rect + 0, (uint16_t)x);
    WW(rect + 2, (uint16_t)y);
    WW(rect + 4, (uint16_t)w);
    WW(rect + 6, (uint16_t)h);
    EAX = 0x1a;
    MOD_CALL(0047fba4);
    if (!EAX)
        return;
    EDX = rect;
    EBX = str;
    ECX = (uint32_t)style;
    PUSH32(0);
    MOD_CALL(0044fa70);
    EDX = EAX;
    EAX = page;
    MOD_CALL(0046101f);
}

/* Descriptor layout as at 0x5fd7cc: x, y, w, h, text ID (32 bits),
 * style, item, help text ID (32 bits) */
void menu_button_desc(uint32_t desc, int x, int y, int w, int h,
                      uint32_t text_id, int style, uint16_t item)
{
    WW(desc + 0, (uint16_t)x);
    WW(desc + 2, (uint16_t)y);
    WW(desc + 4, (uint16_t)w);
    WW(desc + 6, (uint16_t)h);
    WD(desc + 8, text_id);
    WW(desc + 12, (uint16_t)style);
    WW(desc + 14, item);
    WD(desc + 16, text_id);
}

void menu_add_buttons(uint32_t page, uint32_t descs, int count)
{
    EAX = page;
    EDX = (uint32_t)count;
    EBX = descs;
    MOD_CALL(00460fab);
}

/* 0x494b7c measures with a text context of which only the font matters.
 * The width is in AX; the upper half of EAX is left over from the glyph
 * lookup. */
int menu_text_width(uint32_t str, int style)
{
    uint32_t font = RD(FONTS + 4u * RW(STYLES + 34u * (uint32_t)style));
    if (!font)
        return -1;
    memset(MEM + measure, 0, 0x18);
    WD(measure + 4, font);
    EAX = measure;
    EDX = str;
    MOD_CALL(00494b7c);
    return (int16_t)AX;
}

void menu_show(uint32_t page, int number)
{
    EAX = page;
    EDX = (uint32_t)number;
    MOD_CALL(00461338);
}

/* Builds the page in EAX; its number is at +0xc8 */
MOD_REPLACE(0045f8da)
{
    uint32_t page = EAX;
    int number = RW(page + 0xc8);
    MOD_ORIGINAL(0045f8da);
    CPU saved = cpu;
    for (MenuHook *h = hooks; h; h = h->next)
        if (h->built)
            h->built(page, number);
    cpu = saved;
}

/* Menu events: EAX page, BX item, one stack argument, EAX 0 when handled */
MOD_REPLACE(0045ee7a)
{
    uint32_t page = EAX;
    uint16_t item = BX;
    CPU saved = cpu;
    for (MenuHook *h = hooks; h; h = h->next) {
        if (h->event && h->event(page, &item)) {
            cpu = saved;
            EAX = 0;
            MOD_RETURN(4);
        }
    }
    cpu = saved;
    BX = item;
    MOD_ORIGINAL(0045ee7a);
}

/* Text by ID (EAX), returns a string */
MOD_REPLACE(004508a8)
{
    uint32_t id = EAX, ret = RD(ESP);
    for (MenuHook *h = hooks; h; h = h->next) {
        uint32_t s = h->text ? h->text(id, ret) : 0;
        if (s) {
            EAX = s;
            MOD_RETURN(0);
        }
    }
    MOD_ORIGINAL(004508a8);
}

/* Loads the background picture that goes with the page number in EAX */
MOD_REPLACE(004610a9)
{
    uint32_t page = EAX;
    uint16_t number = RW(page + 0xc8);
    if (number < PAGE_FIRST_OURS) {
        MOD_ORIGINAL(004610a9);
        return;
    }
    WW(page + 0xc8, PAGE_OPTIONS);
    MOD_ORIGINAL(004610a9);
    WW(page + 0xc8, number);
}
