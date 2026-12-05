/* module.h for the build with make: gen/ is linked into the program. */
#include "module.h"

const GameModule *module_load(const char *gen_dir)
{
    (void)gen_dir;
    return &game_module;
}
