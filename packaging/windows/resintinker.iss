; Inno Setup script for the ResinTinker Windows installer.
;   iscc /DAppVersion=0.1.0-alpha.1 /DNumericVersion=0.1.0 /DSourceDir=<deployed folder> /DOutputDir=<dir> resintinker.iss
; Per-user install without administrator rights by default (the user can choose "all users"), Start menu entry,
; .rtproj association, in-place upgrades (same AppId), uninstaller.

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
AppName=ResinTinker
AppVersion={#AppVersion}
AppVerName=ResinTinker {#AppVersion}
VersionInfoVersion={#NumericVersion}
AppPublisher=ResinTinker contributors
AppPublisherURL=https://github.com/DeepFoundry/ResinTinker
AppSupportURL=https://github.com/DeepFoundry/ResinTinker/issues
DefaultDirName={autopf}\ResinTinker
DefaultGroupName=ResinTinker
DisableProgramGroupPage=yes
PrivilegesRequired=lowest
PrivilegesRequiredOverridesAllowed=dialog commandline
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
ChangesAssociations=yes
SetupIconFile=..\icons\resintinker.ico
UninstallDisplayIcon={app}\resintinker.exe
OutputDir={#OutputDir}
OutputBaseFilename=ResinTinker-{#AppVersion}-windows-x64-setup
Compression=lzma2/max
SolidCompression=yes
WizardStyle=modern
CloseApplications=yes

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked

[Files]
Source: "{#SourceDir}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs

[InstallDelete]
; Upgrading a ResinForge installation (same AppId, same folder): remove the old executable and shortcuts.
Type: files; Name: "{app}\resinforge.exe"
Type: files; Name: "{autoprograms}\ResinForge.lnk"
Type: files; Name: "{autodesktop}\ResinForge.lnk"

[Icons]
Name: "{autoprograms}\ResinTinker"; Filename: "{app}\resintinker.exe"
Name: "{autodesktop}\ResinTinker"; Filename: "{app}\resintinker.exe"; Tasks: desktopicon

[Registry]
; .rtproj project files open in ResinTinker (HKA: per user or for all users, as installed).
Root: HKA; Subkey: "Software\Classes\.rtproj"; ValueType: string; ValueName: ""; ValueData: "ResinTinker.Project"; Flags: uninsdeletevalue
Root: HKA; Subkey: "Software\Classes\ResinTinker.Project"; ValueType: string; ValueName: ""; ValueData: "ResinTinker project"; Flags: uninsdeletekey
Root: HKA; Subkey: "Software\Classes\ResinTinker.Project\DefaultIcon"; ValueType: string; ValueName: ""; ValueData: "{app}\resintinker.exe,0"
Root: HKA; Subkey: "Software\Classes\ResinTinker.Project\shell\open\command"; ValueType: string; ValueName: ""; ValueData: """{app}\resintinker.exe"" ""%1"""
Root: HKA; Subkey: "Software\Classes\Applications\resintinker.exe\SupportedTypes"; ValueType: string; ValueName: ".rtproj"; ValueData: ""; Flags: uninsdeletekey
; Projects saved by ResinForge (the name up to 0.1.0-alpha.5) open in ResinTinker too; its old registration goes.
Root: HKA; Subkey: "Software\Classes\.rfproj"; ValueType: string; ValueName: ""; ValueData: "ResinTinker.Project"; Flags: uninsdeletevalue
Root: HKA; Subkey: "Software\Classes\Applications\resintinker.exe\SupportedTypes"; ValueType: string; ValueName: ".rfproj"; ValueData: ""
Root: HKA; Subkey: "Software\Classes\ResinForge.Project"; ValueType: none; Flags: deletekey
Root: HKA; Subkey: "Software\Classes\Applications\resinforge.exe"; ValueType: none; Flags: deletekey
Root: HKA; Subkey: "Software\Classes\Applications\resintinker.exe\SupportedTypes"; ValueType: string; ValueName: ".stl"; ValueData: ""

[Run]
Filename: "{app}\resintinker.exe"; Description: "{cm:LaunchProgram,ResinTinker}"; Flags: nowait postinstall skipifsilent
