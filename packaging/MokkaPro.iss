; Inno Setup Script for MokkaPro (Windows 64-bit)
#ifndef MyAppVersion
  #define MyAppVersion "0.8.0"
#endif

[Setup]
AppId={{8F3B5C1A-4A92-4E81-9F60-2E68F3C9B401}
AppName=OpenMokka
AppVersion={#MyAppVersion}
AppPublisher=OpenMokka Open Source Biomechanics Community
AppSupportURL=https://github.com/
DefaultDirName={autopf}\OpenMokka
DefaultGroupName=OpenMokka
AllowNoIcons=yes
OutputDir=..\dist
OutputBaseFilename=OpenMokka-{#MyAppVersion}-win64-setup
Compression=lzma2/max
SolidCompression=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
WizardStyle=modern

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked
Name: "c3dassoc"; Description: "Associate .c3d files with OpenMokka"; GroupDescription: "File Associations:"

[Files]
Source: "..\dist\OpenMokka-{#MyAppVersion}-win64-portable\*"; DestDir: "{app}"; Excludes: "portable.txt"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{group}\OpenMokka"; Filename: "{app}\Mokka.exe"
Name: "{group}\OpenMokka User Manual (PDF)"; Filename: "{app}\MokkaHelp\OpenMokka_User_Manual.pdf"; Check: FileExists(ExpandConstant('{app}\MokkaHelp\OpenMokka_User_Manual.pdf'))
Name: "{group}\{cm:UninstallProgram,OpenMokka}"; Filename: "{uninstallexe}"
Name: "{autodesktop}\OpenMokka"; Filename: "{app}\Mokka.exe"; Tasks: desktopicon

[Registry]
Root: HKCR; Subkey: ".c3d"; ValueType: string; ValueName: ""; ValueData: "OpenMokka.C3DFile"; Flags: uninsdeletevalue; Tasks: c3dassoc
Root: HKCR; Subkey: "OpenMokka.C3DFile"; ValueType: string; ValueName: ""; ValueData: "C3D Biomechanics Acquisition"; Flags: uninsdeletekey; Tasks: c3dassoc
Root: HKCR; Subkey: "OpenMokka.C3DFile\DefaultIcon"; ValueType: string; ValueName: ""; ValueData: "{app}\Mokka.exe,0"; Tasks: c3dassoc
Root: HKCR; Subkey: "OpenMokka.C3DFile\shell\open\command"; ValueType: string; ValueName: ""; ValueData: """{app}\Mokka.exe"" ""%1"""; Tasks: c3dassoc

[Run]
Filename: "{app}\Mokka.exe"; Description: "{cm:LaunchProgram,MokkaPro}"; Flags: nowait postinstall skipifsilent
