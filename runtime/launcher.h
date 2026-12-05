/* The launcher window of the launcher build (docs/launcher.md) and what it
 * asks of the rest of that build. Only the program's own C files include
 * this; the game code TinyCC compiles never sees it, so it may use SDL. */
#ifndef S2R_LAUNCHER_H
#define S2R_LAUNCHER_H

#include <stdbool.h>
#include <stddef.h>

#include <SDL3/SDL.h>

/* How far a long task has come: the worker thread writes, the window
 * reads. total stays 0 while the size is not known. */
typedef struct Progress {
    SDL_AtomicInt done, total;  /* KiB when copying */
} Progress;

/* install.c: whether the data folder holds a copy of a supported game,
 * and the name of its config (s2_v151.json and the like) */
bool module_installed(char *config, size_t configsz);
/* the copy itself, in game/ of the data folder */
const char *module_installed_dir(void);

/* module_tcc.c: the translation of game_dir's S2.EXE into gen_dir.
 * module_translated tells whether gen_dir is up to date; module_translate
 * makes it so, in a process of its own, and returns false with the last
 * message of that process in err when it fails. */
bool module_translated(const char *game_dir, const char *gen_dir);
bool module_translate(const char *game_dir, const char *gen_dir, char *err, size_t errsz);

/* launcher_de.c, launcher_en.c: the window's texts, UTF-8, in the language
 * of the system (German or English) */
typedef enum {
    T_SUBTITLE,
    T_QUIT,
    T_WELCOME_TITLE,
    T_WELCOME_TEXT,
    T_WELCOME_COPY,
    T_CHOOSE_FOLDER,
    T_COPY_TITLE,
    T_COPY_FROM,            /* %s: the folder */
    T_COPY_AMOUNT,          /* %d of %d MB */
    T_DS_TITLE,
    T_DS_TEXT,
    T_DS_CHOOSE,
    T_SKIP,
    T_TRANSLATE_TITLE,
    T_TRANSLATE_TEXT,
    T_PLAY,
    T_CHANGE_FOLDER,
    T_DS_IMPORT,
    T_OPEN_LOG,
    T_GAME,
    T_EDITION_DE,
    T_EDITION_EN,
    T_EDITION_GOG,
    T_DATA_FOLDER,
    T_DS_MAPS,
    T_DS_NONE,
    T_DS_COUNT,             /* %d maps */
    T_DS_DONE,              /* %d maps */
    T_GAME_COPIED,
    T_NOT_DS,
    T_NOT_SAVED,
    T_NO_EXE,
    T_UNKNOWN_EXE,
    T_INCOMPLETE,
    T_COPY_FAILED,
    T_TRANSLATE_FAILED,
    T_GAME_FAILED,
    T_GAME_CRASHED,         /* %d: exit code */
    T_SEE_LOG,
    T_COUNT
} Text;

extern const char *const launcher_de[T_COUNT], *const launcher_en[T_COUNT];
const char *tr(Text t);

#endif
