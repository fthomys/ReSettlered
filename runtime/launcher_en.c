/* English texts of the launcher window (launcher.h), also for every
 * system language other than German. */
#include "launcher.h"

const char *const launcher_en[T_COUNT] = {
    [T_SUBTITLE] = "for The Settlers II Gold Edition",
    [T_QUIT] = "Quit",
    [T_WELCOME_TITLE] = "Welcome",
    [T_WELCOME_TEXT] = "ReSettlered plays The Settlers II Gold on this computer, without DOSBox. "
                       "It does not come with the game; it needs your copy: the German or the "
                       "English Gold Edition 1.51, or the one from GOG.",
    [T_WELCOME_COPY] = "Choose the folder The Settlers II is installed in. It holds the file "
                       "S2.EXE. ReSettlered copies the game files into its data folder and does "
                       "not need that folder afterwards.",
    [T_CHOOSE_FOLDER] = "Choose game folder…",
    [T_COPY_TITLE] = "Copying the game files",
    [T_COPY_FROM] = "from %s",
    [T_COPY_AMOUNT] = "%d of %d MB",
    [T_DS_TITLE] = "Maps from The Settlers DS",
    [T_DS_TEXT] = "The Settlers DS has over a hundred maps for the free game that never came to "
                  "the PC. Given an image of your cartridge (an .nds file), ReSettlered takes "
                  "them, and the game's map chooser gets a \"Settlers DS\" button for them. You "
                  "can do this later, too.",
    [T_DS_CHOOSE] = "Choose image…",
    [T_SKIP] = "Skip",
    [T_TRANSLATE_TITLE] = "Translating the game",
    [T_TRANSLATE_TEXT] = "ReSettlered translates S2.EXE into code for this computer. It takes a "
                         "few seconds and happens again when ReSettlered or the game changes.",
    [T_PLAY] = "Play",
    [T_CHANGE_FOLDER] = "Change game folder…",
    [T_DS_IMPORT] = "Maps from Settlers DS…",
    [T_OPEN_LOG] = "Open the log",
    [T_GAME] = "Game",
    [T_EDITION_DE] = "Die Siedler II Gold Edition 1.51, German",
    [T_EDITION_EN] = "The Settlers II Gold Edition 1.51, English",
    [T_EDITION_GOG] = "The Settlers II Gold Edition 1.51 from GOG",
    [T_DATA_FOLDER] = "Data folder",
    [T_DS_MAPS] = "Maps from Settlers DS",
    [T_DS_NONE] = "none",
    [T_DS_COUNT] = "%d",
    [T_DS_DONE] = "Added %d maps from Settlers DS.",
    [T_GAME_COPIED] = "The game has been copied.",
    [T_NOT_DS] = "That is not an image of The Settlers DS.",
    [T_NOT_SAVED] = "The maps could not be saved.",
    [T_NO_EXE] = "That folder has no S2.EXE.",
    [T_UNKNOWN_EXE] = "ReSettlered does not know that S2.EXE. It plays the Gold Edition 1.51.",
    [T_INCOMPLETE] = "That folder lacks game files.",
    [T_COPY_FAILED] = "Copying failed.",
    [T_TRANSLATE_FAILED] = "Translating S2.EXE failed.",
    [T_GAME_FAILED] = "The game ended with an error:",
    [T_GAME_CRASHED] = "The game ended unexpectedly (code %d).",
    [T_SEE_LOG] = "The log has the details.",
};
