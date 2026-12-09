; Inno Setup script for the ResinForge Windows installer.
;   iscc /DAppVersion=0.1.0-alpha.1 /DNumericVersion=0.1.0 /DSourceDir=<deployed folder> /DOutputDir=<dir> resinforge.iss
; Per-user install without administrator rights by default (the user can choose "all users"), Start menu entry,
; .rfproj association, in-place upgrades (same AppId), uninstaller.

#ifndef AppVersion
  #define AppVersion "0.0.0-dev"
#endif
#ifndef NumericVersion
  #define NumericVersion "0.0.0"
#endif
#ifndef SourceDir
  #error SourceDir (the windeployqt folder) is required
#endif
#ifndef OutputDir
  #define OutputDir "."
#endif

[Setup]
; Never change the AppId: upgrades and uninstalling depend on it.
AppId={{069E421D-D541-4327-984E-AA8DFD137898}
AppName=ResinForge
AppVersion={#AppVersion}
AppVerName=ResinForge {#AppVersion}
VersionInfoVersion={#NumericVersion}
AppPublisher=ResinForge contributors
AppPublisherURL=https://github.com/ResinForge/ResinForge
AppSupportURL=https://github.com/ResinForge/ResinForge/issues
DefaultDirName={autopf}\ResinForge
DefaultGroupName=ResinForge
DisableProgramGroupPage=yes
PrivilegesRequired=lowest
PrivilegesRequiredOverridesAllowed=dialog commandline
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
ChangesAssociations=yes
SetupIconFile=..\icons\resinforge.ico
UninstallDisplayIcon={app}\resinforge.exe
OutputDir={#OutputDir}
OutputBaseFilename=ResinForge-{#AppVersion}-windows-x64-setup
Compression=lzma2/max
SolidCompression=yes
WizardStyle=modern
CloseApplications=yes

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked

[Files]
Source: "{#SourceDir}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{autoprograms}\ResinForge"; Filename: "{app}\resinforge.exe"
Name: "{autodesktop}\ResinForge"; Filename: "{app}\resinforge.exe"; Tasks: desktopicon

[Registry]
; .rfproj project files open in ResinForge (HKA: per user or for all users, as installed).
Root: HKA; Subkey: "Software\Classes\.rfproj"; ValueType: string; ValueName: ""; ValueData: "ResinForge.Project"; Flags: uninsdeletevalue
Root: HKA; Subkey: "Software\Classes\ResinForge.Project"; ValueType: string; ValueName: ""; ValueData: "ResinForge project"; Flags: uninsdeletekey
Root: HKA; Subkey: "Software\Classes\ResinForge.Project\DefaultIcon"; ValueType: string; ValueName: ""; ValueData: "{app}\resinforge.exe,0"
Root: HKA; Subkey: "Software\Classes\ResinForge.Project\shell\open\command"; ValueType: string; ValueName: ""; ValueData: """{app}\resinforge.exe"" ""%1"""
Root: HKA; Subkey: "Software\Classes\Applications\resinforge.exe\SupportedTypes"; ValueType: string; ValueName: ".rfproj"; ValueData: ""; Flags: uninsdeletekey
Root: HKA; Subkey: "Software\Classes\Applications\resinforge.exe\SupportedTypes"; ValueType: string; ValueName: ".stl"; ValueData: ""

[Run]
Filename: "{app}\resinforge.exe"; Description: "{cm:LaunchProgram,ResinForge}"; Flags: nowait postinstall skipifsilent
