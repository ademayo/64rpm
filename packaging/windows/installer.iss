; SPDX-License-Identifier: MIT
#ifndef MyAppVersion
  #define MyAppVersion "1.0.1"
#endif

#define MyAppName "64RPM"
#define MyAppPublisher "64RPM"
#define MyAppExeName "rpm64-editor.exe"
#define SourceDir "..\..\dist\windows-x86_64"

[Setup]
AppId={{7E2B3C4D-5F60-4A7B-8C9D-0E1F2A3B4C5D}
AppName={#MyAppName}
AppVersion={#MyAppVersion}
AppPublisher={#MyAppPublisher}
DefaultDirName={autopf}\64RPM
DefaultGroupName=64RPM
DisableProgramGroupPage=yes
OutputDir=..\..\dist
OutputBaseFilename=64rpm-{#MyAppVersion}-windows-x86_64-setup
SetupIconFile=..\64rpm.ico
UninstallDisplayIcon={app}\{#MyAppExeName}
Compression=lzma2/max
SolidCompression=yes
WizardStyle=modern
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequiredOverridesAllowed=dialog
LicenseFile=..\..\LICENSE

[Tasks]
Name: "desktopicon"; Description: "Create a desktop shortcut"; GroupDescription: "Additional icons:"; Flags: unchecked

[Files]
Source: "{#SourceDir}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{group}\64RPM"; Filename: "{app}\{#MyAppExeName}"
Name: "{group}\Uninstall 64RPM"; Filename: "{uninstallexe}"
Name: "{autodesktop}\64RPM"; Filename: "{app}\{#MyAppExeName}"; Tasks: desktopicon

[Run]
Filename: "{app}\{#MyAppExeName}"; Description: "Launch 64RPM"; Flags: nowait postinstall skipifsilent

[UninstallDelete]
Type: filesandordirs; Name: "{app}\engine"
