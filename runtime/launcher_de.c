/* German texts of the launcher window (launcher.h). */
#include "launcher.h"

const char *const launcher_de[T_COUNT] = {
    [T_SUBTITLE] = "für Die Siedler II Gold Edition",
    [T_QUIT] = "Beenden",
    [T_BACK] = "Zurück",
    [T_OK] = "OK",
    [T_ERROR] = "Fehler",
    [T_WELCOME_TITLE] = "Willkommen",
    [T_WELCOME_TEXT] = "ReSettlered II spielt Die Siedler II Gold auf diesem Rechner, ohne "
        "DOSBox. Das Spiel selbst bringt es nicht mit, es braucht Ihre Kopie: "
        "die deutsche oder die englische Gold Edition 1.51 oder die Fassung von "
        "GOG.",
    [T_WELCOME_COPY] = "Wählen Sie den Ordner, in dem Die Siedler II installiert ist (er "
        "enthält S2.EXE). ReSettlered II kopiert die Spieldateien in seinen "
        "Datenordner und braucht den Ordner danach nicht mehr.",
    [T_IMPROVEMENTS] = "ReSettlered-II-Verbesserungen einschalten",
    [T_IMPROVEMENTS_HINT] = "Karte mit Tasten bewegen, mit der mittleren oder rechten Maustaste "
        "greifen, mit dem Mausrad zoomen, Discord-Status. Ohne Haken startet das Spiel wie das "
        "Original; jede Verbesserung lässt sich dann im Spiel unter Optionen, "
        "ReSettlered II einzeln einschalten.",
    [T_CHOOSE_FOLDER] = "Spielordner wählen…",
    [T_COPY_TITLE] = "Die Spieldateien werden kopiert",
    [T_COPY_FROM] = "aus %s",
    [T_COPY_AMOUNT] = "%d von %d MB",
    [T_DS_TITLE] = "Karten von Die Siedler DS",
    [T_DS_TEXT] = "Die Siedler DS hat über hundert Karten für das freie Spiel, die es auf "
        "dem PC nie gab. Mit einem Abbild Ihres Moduls (einer .nds-Datei) "
        "übernimmt ReSettlered II sie, und die Kartenauswahl im Spiel bekommt "
        "dafür den Knopf „Siedler DS“. Das geht auch später unter Karten.",
    [T_DS_CHOOSE] = "Abbild wählen…",
    [T_SKIP] = "Überspringen",
    [T_TRANSLATE_TITLE] = "Das Spiel wird übersetzt",
    [T_TRANSLATE_TEXT] = "ReSettlered II übersetzt S2.EXE in Code für diesen Rechner. Das dauert "
        "ein paar Sekunden und geschieht wieder, wenn ReSettlered II oder das "
        "Spiel sich ändert.",
    [T_PLAY] = "Spielen",
    [T_MAPS] = "Karten",
    [T_SETTINGS] = "Einstellungen",
    [T_TOOLS] = "Werkzeuge",
    [T_EDITION_DE] = "Die Siedler II Gold Edition 1.51, deutsch",
    [T_EDITION_EN] = "The Settlers II Gold Edition 1.51, englisch",
    [T_EDITION_GOG] = "The Settlers II Gold Edition 1.51 von GOG",
    [T_GAME_COPIED] = "Das Spiel ist kopiert.",
    [T_MAPS_TEXT] = "Eigene Karten (.swd und .wld) erscheinen im freien Spiel unter "
        "Szenario, Eigene. Die Karten von Siedler DS bekommen dort einen "
        "eigenen Knopf.",
    [T_MAPS_COUNT] = "Eigene Karten: %d    Karten von Siedler DS: %d",
    [T_DS_IMPORT] = "Karten von Siedler DS…",
    [T_MAP_IMPORT] = "Karte importieren…",
    [T_MAPS_OPEN] = "Ordner „Eigene“ öffnen",
    [T_DS_DONE] = "%d Karten von Siedler DS übernommen.",
    [T_MAP_DONE] = "Karte übernommen als %s.",
    [T_SETTINGS_TEXT] = "Gilt ab dem nächsten Spielstart. Alles Weitere stellt das Spiel selbst "
        "unter Optionen ein.",
    [T_SET_FULLSCREEN] = "Vollbild: %s",
    [T_SET_SCALING] = "Skalierung: %s",
    [T_SET_MUSIC] = "Musik: %s",
    [T_SET_LANGUAGE] = "Sprache: Deutsch",
    [T_SET_STYLE] = "Spielweise: %s",
    [T_SET_LOG] = "Log: %s",
    [T_ON] = "an",
    [T_OFF] = "aus",
    [T_SHARP] = "scharfe Pixel",
    [T_SMOOTH] = "weich",
    [T_MUSIC_AUTO] = "automatisch",
    [T_MUSIC_FM] = "FM",
    [T_MUSIC_GM] = "General MIDI",
    [T_STYLE_RS] = "ReSettlered II",
    [T_STYLE_ORIGINAL] = "Original",
    [T_LOG_NORMAL] = "normal",
    [T_LOG_DEBUG] = "ausführlich",
    [T_LOG_TRACE] = "alles",
    [T_TOOLS_TEXT] = "Für den Fall, dass etwas nicht läuft. Der Log hilft bei einer "
        "Fehlermeldung auf GitHub.",
    [T_CHANGE_FOLDER] = "Spielordner wechseln…",
    [T_RETRANSLATE] = "Neu übersetzen",
    [T_CHECK] = "Spielkopie prüfen",
    [T_OPEN_SAVES] = "Spielstände öffnen",
    [T_OPEN_DATA] = "Datenordner öffnen",
    [T_OPEN_LOG] = "Log öffnen",
    [T_CHECK_OK] = "Die Spielkopie ist vollständig: %s.",
    [T_CHECK_BAD] = "Der Spielkopie fehlt etwas. Bitte unter Werkzeuge den Spielordner neu "
        "wählen.",
    [T_TRANSLATED] = "S2.EXE ist neu übersetzt.",
    [T_NOT_DS] = "Das ist kein Abbild von Die Siedler DS.",
    [T_NOT_MAP] = "Das ist keine Karte von Die Siedler II.",
    [T_NOT_SAVED] = "Die Karten ließen sich nicht speichern.",
    [T_NO_EXE] = "In diesem Ordner ist keine S2.EXE.",
    [T_UNKNOWN_EXE] = "Diese S2.EXE kennt ReSettlered II nicht. Es spielt die Gold Edition 1.51.",
    [T_INCOMPLETE] = "Diesem Ordner fehlen Spieldateien.",
    [T_COPY_FAILED] = "Das Kopieren ist fehlgeschlagen.",
    [T_TRANSLATE_FAILED] = "Das Übersetzen von S2.EXE ist fehlgeschlagen.",
    [T_GAME_FAILED] = "Das Spiel wurde mit einem Fehler beendet:",
    [T_GAME_CRASHED] = "Das Spiel wurde unerwartet beendet (Code %d).",
    [T_SEE_LOG] = "Einzelheiten stehen im Log.",
    [T_UPDATE_AVAILABLE] = "ReSettlered II %s ist da.",
    [T_UPDATE_BUTTON] = "Aktualisieren",
    [T_UPDATE_TITLE] = "ReSettlered II wird aktualisiert",
    [T_UPDATE_TEXT] = "Version %s wird geladen und installiert. Danach startet ReSettlered II "
        "neu.",
    [T_UPDATE_FAILED] = "Das Update ist fehlgeschlagen.",
    [T_SET_UPDATES] = "Updates: %s",
    [T_UPD_STABLE] = "stabil",
    [T_UPD_NIGHTLY] = "Nightly",
    [T_CHECK_UPDATES] = "Nach Updates suchen",
    [T_UPDATE_NONE] = "ReSettlered II ist auf dem neuesten Stand.",
    [T_UPDATE_CHECK_FAILED] = "GitHub war für die Suche nach Updates nicht erreichbar; "
        "Einzelheiten stehen im Log.",
    [T_UPDATE_SELF_BUILT] = "Dieses Programm ist selbst gebaut und aktualisiert sich nicht; "
        "git pull holt die neue Version.",
};
