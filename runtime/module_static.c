/* module.h for the build with make: gen/ is linked into the program. */
#include "module.h"
#include "rt.h"

void module_init(int argc, char **argv)
{
    (void)argc;
    (void)argv;
}

const char *module_game_dir(void)
{
    return ".";
}

void module_install(const char *from_dir)
{
    (void)from_dir;
    fatal("--install is for the launcher build (make tcc), which translates the game itself");
}

const GameModule *module_load(const char *gen_dir)
{
    (void)gen_dir;
    return &game_module;
}
