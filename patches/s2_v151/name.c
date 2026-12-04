/* "ReSettlered - Linux - <git revision>" on the main menu, one line above
 * the game's "© BlueByte 1997 - Deutsch - V1.51" and made the same way: a
 * text widget (0x44fa70) in the same style, so it gets the game's font and
 * colour.
 *
 * 0x45f8da builds every menu page; the page number is at page +0xc8 and the
 * main menu is page 1. The copyright line is text 0x163 in a widget at x 0,
 * y 460, 270 wide. Text widgets always centre their text, so the new
 * widget is exactly as wide as its text and starts where the copyright
 * text starts, which makes the two lines flush left. */
#include <stdio.h>
#include <string.h>

#include "mod.h"

#define PAGE_MAIN   1
#define TEXT_COPYRIGHT 0x163
#define LINE_X      0
#define LINE_Y      460
#define LINE_W      270
#define LINE_H      20

#define FONTS       0x618b2cu   /* font objects by number */
#define STYLES      0x5fc702u   /* 34 bytes per style, font number first */

static uint32_t text, rect, measure;

static void init(void)
{
    char s[64];
    snprintf(s, sizeof s, "ReSettlered - %s - %s", rt_platform, rt_revision);
    text = mod_alloc(sizeof s);
    memcpy(MEM + text, s, sizeof s);
    rect = mod_alloc(8);
    measure = mod_alloc(0x18);
}

MOD("name", init);

/* Width of a string in the font of text style 0, through the game's own
 * 0x494b7c with a text context that has only the font set */
static int text_width(uint32_t s)
{
    uint32_t font = RD(FONTS + 4u * RW(STYLES));
    if (!font)
        return -1;
    memset(MEM + measure, 0, 0x18);
    WD(measure + 4, font);
    EAX = measure;
    EDX = s;
    MOD_CALL(00494b7c);
    return (int)EAX;
}

static int copyright_left(int *ours)
{
    EAX = TEXT_COPYRIGHT;
    MOD_CALL(004508a8);
    int theirs = text_width(EAX);
    *ours = text_width(text);
    if (theirs < 0 || *ours < 0 || theirs > LINE_W)
        return -1;
    return LINE_X + (LINE_W - theirs) / 2;
}

/* Builds the menu page in EAX */
MOD_REPLACE(0045f8da)
{
    uint32_t page = EAX;
    bool main_menu = RW(page + 0xc8) == PAGE_MAIN;
    MOD_ORIGINAL(0045f8da);
    if (!main_menu)
        return;
    CPU saved = cpu;
    int w, x = copyright_left(&w);
    if (x < 0) {
        x = LINE_X;
        w = LINE_W;
    }
    WW(rect + 0, (uint16_t)x);
    WW(rect + 2, LINE_Y - LINE_H);
    WW(rect + 4, (uint16_t)w);
    WW(rect + 6, LINE_H);
    EAX = 0x1a;
    MOD_CALL(0047fba4);
    if (EAX) {
        EDX = rect;
        EBX = text;
        ECX = 0;
        PUSH32(0);
        MOD_CALL(0044fa70);
        EDX = EAX;
        EAX = page;
        MOD_CALL(0046101f);
    }
    cpu = saved;
}
