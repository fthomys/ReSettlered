/* Picks the table of lang.h for the game's language. */
#include "lang.h"
#include "addr.h"
#include "mod.h"

const char *lang(LangText id)
{
    const char *const *table = RW(LANGUAGE) == 1 ? lang_de : lang_en;
    return table[id] ? table[id] : lang_en[id];
}
