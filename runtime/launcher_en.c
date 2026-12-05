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
    [T_WELCOME_TEXT] = "With ReSettlered II you play The Settlers II Gold Edition as a "
        "native program, without DOSBox. The game is not included. You need your own "
        "copy: the German or English Gold Edition 1.51, or the GOG version.",
    [T_WELCOME_COPY] = "Choose the folder The Settlers II is installed in (the one with "
        "S2.EXE). The game files are copied into ReSettlered II's data folder, so the "
        "folder is not needed afterwards.",
    [T_IMPROVEMENTS] = "Turn on the ReSettlered II improvements",
    [T_IMPROVEMENTS_HINT] = "Move the map with the keys, grab it with the middle or "
        "right mouse button, zoom with the wheel, show your game in Discord. Without the "
        "tick the game starts like the original, and you can turn on each improvement "
        "later in the game under Options, ReSettlered II.",
    [T_CHOOSE_FOLDER] = "Choose game folder…",
    [T_COPY_TITLE] = "Copying the game files",
    [T_COPY_FROM] = "from %s",
    [T_COPY_AMOUNT] = "%d of %d MB",
    [T_DS_TITLE] = "Maps from The Settlers DS",
    [T_DS_TEXT] = "The Settlers DS has over a hundred maps for the free game that never "
        "came out on the PC. Choose an image of your cartridge (an .nds file) to add "
        "them, and the game's map chooser lists them under \"Settlers DS\". You can also do "
        "this later under Maps.",
    [T_DS_CHOOSE] = "Choose image…",
    [T_SKIP] = "Skip",
    [T_TRANSLATE_TITLE] = "Translating the game",
    [T_TRANSLATE_TEXT] = "S2.EXE is translated into code for this device. This takes a "
        "few seconds and happens again after an update of ReSettlered II or the game.",
    [T_PLAY] = "Play",
    [T_MAPS] = "Maps",
    [T_SETTINGS] = "Settings",
    [T_TOOLS] = "Tools",
    [T_EDITION_DE] = "Die Siedler II Gold Edition 1.51, German",
    [T_EDITION_EN] = "The Settlers II Gold Edition 1.51, English",
    [T_EDITION_GOG] = "The Settlers II Gold Edition 1.51 from GOG",
    [T_GAME_COPIED] = "The game has been copied.",
    [T_MAPS_TEXT] = "Your own maps (.swd and .wld) show up in the free game's map "
        "chooser, in the game's section for your own maps. Maps from Settlers DS get "
        "their own button there.",
    [T_MAPS_COUNT] = "Your maps: %d    Maps from Settlers DS: %d",
    [T_DS_IMPORT] = "Maps from Settlers DS…",
    [T_MAP_IMPORT] = "Import a map…",
    [T_MAPS_OPEN] = "Open the \"Own\" folder",
    [T_DS_DONE] = "Added %d maps from Settlers DS.",
    [T_MAP_DONE] = "Added the map as %s.",
    [T_SETTINGS_TEXT] = "These apply from the next game start. All other settings are "
        "in the game under Options.",
    [T_SET_FULLSCREEN] = "Fullscreen: %s",
    [T_SET_SCALING] = "Scaling: %s",
    [T_SET_MUSIC] = "Music: %s",
    [T_SET_LANGUAGE] = "Language: English",
    [T_SET_STYLE] = "Mode: %s",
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
    [T_TOOLS_TEXT] = "Help for when something goes wrong. Attach the log to a bug "
        "report on GitHub.",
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
    [T_UNKNOWN_EXE] = "ReSettlered II does not know this S2.EXE. It supports the Gold "
        "Edition 1.51.",
    [T_INCOMPLETE] = "That folder lacks game files.",
    [T_COPY_FAILED] = "Copying failed.",
    [T_TRANSLATE_FAILED] = "Translating S2.EXE failed.",
    [T_GAME_FAILED] = "The game stopped with an error:",
    [T_GAME_CRASHED] = "The game stopped unexpectedly (code %d).",
    [T_SEE_LOG] = "Details are in the log.",
    [T_UPDATE_AVAILABLE] = "ReSettlered II %s is available.",
    [T_UPDATE_BUTTON] = "Update",
    [T_UPDATE_TITLE] = "Updating ReSettlered II",
    [T_UPDATE_TEXT] = "Downloading and installing version %s. ReSettlered II restarts "
        "when it is done.",
    [T_UPDATE_FAILED] = "The update failed.",
    [T_SET_UPDATES] = "Updates: %s",
    [T_UPD_STABLE] = "stable",
    [T_UPD_NIGHTLY] = "nightly",
    [T_CHECK_UPDATES] = "Check for updates",
    [T_UPDATE_NONE] = "ReSettlered II is up to date.",
    [T_UPDATE_CHECK_FAILED] = "Could not reach GitHub to check for updates. Details are "
        "in the log.",
    [T_UPDATE_SELF_BUILT] = "This copy was built from source and does not update "
        "itself. Use git pull to get the new version.",
    [T_LANGUAGE_TITLE] = "Language",
    /* the phone's touch bar beside the game (hud.c), 80 design pixels wide */
    [T_HUD_MENU] = "Menu",
    [T_HUD_SITES] = "Sites",
    [T_HUD_RIGHT] = "Right",
    [T_HUD_SPEED] = "Speed",
    [T_HUD_PAUSE] = "Pause",
};
