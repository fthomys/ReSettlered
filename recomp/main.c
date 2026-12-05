/* Command line of the recompiler for the build with make:
 * recomp <game dir> [-o gen] [-c config dir] */
#include <stdio.h>
#include <string.h>

#include "recomp.h"

int main(int argc, char **argv)
{
    const char *game = NULL, *out = "gen", *config = "config";
    for (int i = 1; i < argc; i++) {
        if ((!strcmp(argv[i], "-o") || !strcmp(argv[i], "--out")) && i + 1 < argc)
            out = argv[++i];
        else if ((!strcmp(argv[i], "-c") || !strcmp(argv[i], "--config")) && i + 1 < argc)
            config = argv[++i];
        else if (!game && argv[i][0] != '-')
            game = argv[i];
        else {
            fprintf(stderr, "usage: %s <game dir> [-o gen] [-c config dir]\n", argv[0]);
            return 2;
        }
    }
    if (!game) {
        fprintf(stderr, "usage: %s <game dir> [-o gen] [-c config dir]\n", argv[0]);
        return 2;
    }
    recomp_run(game, out, config);
    return 0;
}
