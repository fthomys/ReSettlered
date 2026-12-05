# The ReSettlered II logo

A gold blackletter R in the style of the game's title lettering that fills
the picture, with a large II in Roman capitals (Cinzel Black) over its
lower right leg, in the same gold with a thinner, darker outline (the
blackletter's I reads as J), the project's own work under its license. The game's lettering belongs to Blue
Byte; only its style is borrowed.

| File | Use |
|---|---|
| `logo.png` | 1024 pixels: the picture in Discord (art asset "logo" of the ReSettlered II application in the developer portal), and wherever the project needs its logo |
| `icon-16.png` to `icon-256.png` | the window and task bar icon; the build turns them into `build/icon.c` with `tools/pngtoc.c`; the AppImage's icon is `icon-256.png` |
| `icon.ico` | the same sizes for Windows: the program's icon in Explorer (`packaging/windows/resettlered.rc`) and the installer's |
| `icon.icns` | the macOS app's icon, 16 to 1024 pixels |
| `installer-back-*.png` | the Windows installer's background, the launcher's dark stone (`WizardBackImageFile`) |
| `installer-side-*.png` | the installer's first and last page: a framed window with the logo and the name (`WizardImageFile`) |
| `installer-small-*.png` | the R in the corner of the installer's other pages (`WizardSmallImageFile`) |

All of them come from `tools/logo.py`, which draws the R in UnifrakturCook
(`third_party/unifrakturcook`, SIL Open Font License 1.1) at four times
each size and scales it down. The installer's pictures come in the sizes
Inno Setup's areas have at 100, 150, 200 and 250 percent display scaling,
and Setup takes the closest; their stone and frame edges are the noise
textures of `runtime/ui.c`, made the same way. To change the logo, change the script and
run it (it needs Pillow); the build only reads the PNG files.

For Discord, upload `logo.png` in the developer portal under Rich
Presence, Art Assets, with the name `logo`; `runtime/discord.c` asks for
that name. The same file can serve as the application's icon there.
