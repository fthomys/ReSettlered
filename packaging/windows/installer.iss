; The Windows installer, built by Inno Setup in the CI from the folder
; tools/package.sh made:
;   ISCC /DVersion=v0.1.0 /DSource=dist\ReSettlered /DOutput=dist installer.iss
; It installs for the current user without asking for administrator
; rights. Uninstalling leaves the data folder (%APPDATA%\ReSettlered) with
; the saved games and the copy of the game alone.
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
PrivilegesRequired=lowest
PrivilegesRequiredOverridesAllowed=dialog
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
OutputDir={#Output}
OutputBaseFilename=ReSettlered-{#Version}-windows-x86_64-setup
SetupIconFile=..\..\assets\icon.ico
UninstallDisplayIcon={app}\ReSettlered.exe
Compression=lzma2
SolidCompression=yes
WizardStyle=modern

[Languages]
Name: "en"; MessagesFile: "compiler:Default.isl"
Name: "de"; MessagesFile: "compiler:Languages\German.isl"

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked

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
