/* English texts of the launcher window (launcher.h), also for every
 * system language other than German. */
#include "launcher.h"

const char *const launcher_en[T_COUNT] = {
    [T_SUBTITLE] = "for The Settlers II Gold Edition",
    [T_QUIT] = "Quit",
    [T_BACK] = "Back",
    [T_OK] = "OK",
    [T_ERROR] = "Error",
    [T_WELCOME_TITLE] = "Welcome",
    [T_WELCOME_TEXT] = "ReSettlered II plays The Settlers II Gold on this computer, without "
        "DOSBox. It does not come with the game; it needs your copy: the German "
        "or the English Gold Edition 1.51, or the one from GOG.",
    [T_WELCOME_COPY] = "Choose the folder The Settlers II is installed in (it holds S2.EXE). "
        "ReSettlered II copies the game files into its data folder and does not "
        "need that folder afterwards.",
    [T_IMPROVEMENTS] = "Turn on the ReSettlered II improvements",
    [T_IMPROVEMENTS_HINT] = "Moving the map with the keys, grabbing it with the middle or the "
        "right button, zooming with the wheel, the Discord status. Without the tick the game "
        "starts as the original; each improvement can then be turned on in the "
        "game under Options, ReSettlered II.",
    [T_CHOOSE_FOLDER] = "Choose game folder…",
    [T_COPY_TITLE] = "Copying the game files",
    [T_COPY_FROM] = "from %s",
    [T_COPY_AMOUNT] = "%d of %d MB",
    [T_DS_TITLE] = "Maps from The Settlers DS",
    [T_DS_TEXT] = "The Settlers DS has over a hundred maps for the free game that never "
        "came to the PC. Given an image of your cartridge (an .nds file), "
        "ReSettlered II takes them, and the game's map chooser gets a \"Settlers "
        "DS\" button for them. You can do this later under Maps, too.",
    [T_DS_CHOOSE] = "Choose image…",
    [T_SKIP] = "Skip",
    [T_TRANSLATE_TITLE] = "Translating the game",
    [T_TRANSLATE_TEXT] = "ReSettlered II translates S2.EXE into code for this computer. It takes a "
        "few seconds and happens again when ReSettlered II or the game changes.",
    [T_PLAY] = "Play",
    [T_MAPS] = "Maps",
    [T_SETTINGS] = "Settings",
    [T_TOOLS] = "Tools",
    [T_EDITION_DE] = "Die Siedler II Gold Edition 1.51, German",
    [T_EDITION_EN] = "The Settlers II Gold Edition 1.51, English",
    [T_EDITION_GOG] = "The Settlers II Gold Edition 1.51 from GOG",
    [T_GAME_COPIED] = "The game has been copied.",
    [T_MAPS_TEXT] = "Maps of your own (.swd and .wld) appear in the free game's map "
        "chooser with the game's section for your own maps. The maps from "
        "Settlers DS get a button of their own there.",
    [T_MAPS_COUNT] = "Your maps: %d    Maps from Settlers DS: %d",
    [T_DS_IMPORT] = "Maps from Settlers DS…",
    [T_MAP_IMPORT] = "Import a map…",
    [T_MAPS_OPEN] = "Open the \"Own\" folder",
    [T_DS_DONE] = "Added %d maps from Settlers DS.",
    [T_MAP_DONE] = "Added the map as %s.",
    [T_SETTINGS_TEXT] = "Takes effect at the next start of the game. Everything else is set in "
        "the game under Options.",
    [T_SET_FULLSCREEN] = "Fullscreen: %s",
    [T_SET_SCALING] = "Scaling: %s",
    [T_SET_MUSIC] = "Music: %s",
    [T_SET_LANGUAGE] = "Language: English",
    [T_SET_STYLE] = "Way to play: %s",
    [T_SET_LOG] = "Log: %s",
    [T_ON] = "on",
    [T_OFF] = "off",
    [T_SHARP] = "sharp pixels",
    [T_SMOOTH] = "smooth",
    [T_MUSIC_AUTO] = "automatic",
    [T_MUSIC_FM] = "FM",
    [T_MUSIC_GM] = "General MIDI",
    [T_STYLE_RS] = "ReSettlered II",
    [T_STYLE_ORIGINAL] = "original",
    [T_LOG_NORMAL] = "normal",
    [T_LOG_DEBUG] = "detailed",
    [T_LOG_TRACE] = "everything",
    [T_TOOLS_TEXT] = "For when something does not work. The log helps with a bug report on "
        "GitHub.",
    [T_CHANGE_FOLDER] = "Change game folder…",
    [T_RETRANSLATE] = "Translate again",
    [T_CHECK] = "Check the game copy",
    [T_OPEN_SAVES] = "Open saved games",
    [T_OPEN_DATA] = "Open data folder",
    [T_OPEN_LOG] = "Open the log",
    [T_CHECK_OK] = "The game copy is complete: %s.",
    [T_CHECK_BAD] = "The game copy is missing something. Please choose the game folder "
        "again under Tools.",
    [T_TRANSLATED] = "S2.EXE has been translated again.",
    [T_NOT_DS] = "That is not an image of The Settlers DS.",
    [T_NOT_MAP] = "That is not a map of The Settlers II.",
    [T_NOT_SAVED] = "The maps could not be saved.",
    [T_NO_EXE] = "That folder has no S2.EXE.",
    [T_UNKNOWN_EXE] = "ReSettlered II does not know that S2.EXE. It plays the Gold Edition 1.51.",
    [T_INCOMPLETE] = "That folder lacks game files.",
    [T_COPY_FAILED] = "Copying failed.",
    [T_TRANSLATE_FAILED] = "Translating S2.EXE failed.",
    [T_GAME_FAILED] = "The game ended with an error:",
    [T_GAME_CRASHED] = "The game ended unexpectedly (code %d).",
    [T_SEE_LOG] = "The log has the details.",
    [T_UPDATE_AVAILABLE] = "ReSettlered II %s is available.",
    [T_UPDATE_BUTTON] = "Update",
    [T_UPDATE_TITLE] = "Updating ReSettlered II",
    [T_UPDATE_TEXT] = "Version %s is downloaded and installed. ReSettlered II then starts "
        "again.",
    [T_UPDATE_FAILED] = "The update failed.",
    [T_SET_UPDATES] = "Updates: %s",
    [T_UPD_STABLE] = "stable",
    [T_UPD_NIGHTLY] = "nightly",
    [T_CHECK_UPDATES] = "Check for updates",
    [T_UPDATE_NONE] = "ReSettlered II is up to date.",
    [T_UPDATE_CHECK_FAILED] = "GitHub could not be reached to look for updates; the log has "
        "the details.",
    [T_UPDATE_SELF_BUILT] = "This program was built from the source and does not update "
        "itself; git pull brings the new version.",
};
