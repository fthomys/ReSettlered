; The Windows installer, built by Inno Setup in the CI from the folder
; tools/package.sh made:
;   ISCC /DVersion=v0.1.0 /DSource=dist\ReSettlered /DOutput=dist installer.iss
; It installs for the current user without asking for administrator
; rights, in German or English after the Windows display language. Its
; pictures come from tools/logo.py and give it the launcher window's look:
; dark stone, a framed window, the gold logo. Uninstalling asks before it
; deletes the data folder (%APPDATA%\ReSettlered), since that holds the
; saved games and the copy of the game.
#if VER < EncodeVer(6, 7, 0)
  #error Inno Setup 6.7 or newer is needed: the background picture (WizardBackImageFile) came with it
#endif
#ifndef Version
  #define Version "dev"
#endif
#ifndef Source
  #define Source "..\..\dist\ReSettlered"
#endif
#ifndef Output
  #define Output "..\..\dist"
#endif

[Setup]
AppId={{6A9D706A-DBBB-45C2-901D-C884DAD800DC}
AppName=ReSettlered
AppVersion={#Version}
AppVerName=ReSettlered {#Version}
AppPublisher=ReSettlered
AppPublisherURL=https://github.com/fthomys/ReSettlered
AppSupportURL=https://github.com/fthomys/ReSettlered/issues
DefaultDirName={autopf}\ReSettlered
DefaultGroupName=ReSettlered
DisableProgramGroupPage=yes
; the welcome page says what the game needs; the summary before copying
; would only repeat the folder
DisableWelcomePage=no
DisableReadyPage=yes
; per user, with no question about it; /ALLUSERS still installs for everyone
PrivilegesRequired=lowest
PrivilegesRequiredOverridesAllowed=commandline
ShowLanguageDialog=auto
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
OutputDir={#Output}
OutputBaseFilename=ReSettlered-{#Version}-windows-x86_64-setup
SetupIconFile=..\..\assets\icon.ico
UninstallDisplayIcon={app}\ReSettlered.exe
Compression=lzma2
SolidCompression=yes
; dark like the launcher, whatever Windows is set to
WizardStyle=modern dark
WizardBackImageFile=..\..\assets\installer-back-*.png
WizardImageFile=..\..\assets\installer-side-*.png
WizardSmallImageFile=..\..\assets\installer-small-*.png
; behind the pictures, should Setup not draw the background through them
WizardImageBackColor=$14100e
WizardSmallImageBackColor=$211b1a

[Languages]
Name: "en"; MessagesFile: "compiler:Default.isl"
Name: "de"; MessagesFile: "compiler:Languages\German.isl"

[Messages]
en.WelcomeLabel2=This will install [name/ver] on your computer.%n%nReSettlered plays The Settlers II Gold Edition on today's Windows, without DOSBox. It does not come with the game: it needs your copy, the German or English Gold Edition 1.51 or the one from GOG. On its first start it asks for the folder the game is installed in.
de.WelcomeLabel2=Dieser Assistent installiert [name/ver] auf Ihrem Computer.%n%nReSettlered spielt Die Siedler II Gold Edition unter aktuellem Windows, ohne DOSBox. Das Spiel selbst bringt es nicht mit, es braucht Ihre Kopie: die deutsche oder englische Gold Edition 1.51 oder die Fassung von GOG. Beim ersten Start fragt es nach dem Ordner, in dem das Spiel installiert ist.
en.FinishedLabel=ReSettlered is installed. Start it from the Start menu or the desktop.
de.FinishedLabel=ReSettlered ist installiert. Sie starten es über das Startmenü oder den Desktop.

[CustomMessages]
en.DeleteData=Also delete ReSettlered's data folder?%n%n%1%n%nIt holds your saved games, the settings and ReSettlered's copy of the game. Keep it to play on after installing ReSettlered again.
de.DeleteData=Auch den Datenordner von ReSettlered löschen?%n%n%1%n%nEr enthält Ihre Spielstände, die Einstellungen und die Spielkopie von ReSettlered. Behalten Sie ihn, um nach einer neuen Installation weiterzuspielen.

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"

[Files]
Source: "{#Source}\*"; DestDir: "{app}"; Flags: recursesubdirs createallsubdirs ignoreversion

[InstallDelete]
; files of an older version that this one no longer has
Type: filesandordirs; Name: "{app}\tcc"

[Icons]
Name: "{autoprograms}\ReSettlered"; Filename: "{app}\ReSettlered.exe"
Name: "{autodesktop}\ReSettlered"; Filename: "{app}\ReSettlered.exe"; Tasks: desktopicon

[Run]
Filename: "{app}\ReSettlered.exe"; Description: "{cm:LaunchProgram,ReSettlered}"; Flags: nowait postinstall skipifsilent

[Code]
// The data folder is SDL's preferences folder (runtime/userdata.c). A
// silent uninstall keeps it: nobody was asked.
procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
var
  Data: String;
begin
  if CurUninstallStep <> usPostUninstall then
    Exit;
  Data := ExpandConstant('{userappdata}\ReSettlered');
  if DirExists(Data) and not UninstallSilent and
     (MsgBox(FmtMessage(CustomMessage('DeleteData'), [Data]), mbConfirmation, MB_YESNO or MB_DEFBUTTON2) = IDYES) then
    DelTree(Data, True, True, True);
end;
