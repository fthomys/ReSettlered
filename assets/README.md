# The ReSettlered logo

A gold blackletter R in the style of the game's title lettering, the
project's own work under its license. The game's lettering belongs to Blue
Byte; only its style is borrowed.

| File | Use |
|---|---|
| `logo.png` | 1024 pixels: the picture in Discord (art asset "logo" of the ReSettlered application in the developer portal), and wherever the project needs its logo |
| `icon-16.png` to `icon-256.png` | the window and task bar icon; the build turns them into `build/icon.c` with `tools/pngtoc.py` |

All of them come from `tools/logo.py`, which draws the R in UnifrakturCook
(`third_party/unifrakturcook`, SIL Open Font License 1.1) at four times
each size and scales it down. To change the logo, change the script and
run it (it needs Pillow); the build only reads the PNG files.

For Discord, upload `logo.png` in the developer portal under Rich
Presence, Art Assets, with the name `logo`; `runtime/discord.c` asks for
that name. The same file can serve as the application's icon there.
