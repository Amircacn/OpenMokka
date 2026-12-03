; Inno Setup Script for MokkaPro (Windows 64-bit)
#ifndef MyAppVersion
  #define MyAppVersion "0.7.0"
#endif

[Setup]
AppId={{8F3B5C1A-4A92-4E81-9F60-2E68F3C9B401}
AppName=MokkaPro
AppVersion={#MyAppVersion}
AppPublisher=MokkaPro / Biomechanical ToolKit Community
AppSupportURL=https://github.com/
DefaultDirName={autopf}\MokkaPro
DefaultGroupName=MokkaPro
AllowNoIcons=yes
OutputDir=..\dist
OutputBaseFilename=MokkaPro-{#MyAppVersion}-win64-setup
Compression=lzma2/max
SolidCompression=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
WizardStyle=modern

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked
Name: "c3dassoc"; Description: "Associate .c3d files with MokkaPro"; GroupDescription: "File Associations:"

[Files]
Source: "..\dist\MokkaPro-{#MyAppVersion}-win64-portable\*"; DestDir: "{app}"; Excludes: "portable.txt"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{group}\MokkaPro"; Filename: "{app}\Mokka.exe"
Name: "{group}\{cm:UninstallProgram,MokkaPro}"; Filename: "{uninstallexe}"
Name: "{autodesktop}\MokkaPro"; Filename: "{app}\Mokka.exe"; Tasks: desktopicon

[Registry]
Root: HKCR; Subkey: ".c3d"; ValueType: string; ValueName: ""; ValueData: "MokkaPro.C3DFile"; Flags: uninsdeletevalue; Tasks: c3dassoc
Root: HKCR; Subkey: "MokkaPro.C3DFile"; ValueType: string; ValueName: ""; ValueData: "C3D Biomechanics Acquisition"; Flags: uninsdeletekey; Tasks: c3dassoc
Root: HKCR; Subkey: "MokkaPro.C3DFile\DefaultIcon"; ValueType: string; ValueName: ""; ValueData: "{app}\Mokka.exe,0"; Tasks: c3dassoc
Root: HKCR; Subkey: "MokkaPro.C3DFile\shell\open\command"; ValueType: string; ValueName: ""; ValueData: """{app}\Mokka.exe"" ""%1"""; Tasks: c3dassoc

[Run]
Filename: "{app}\Mokka.exe"; Description: "{cm:LaunchProgram,MokkaPro}"; Flags: nowait postinstall skipifsilent
