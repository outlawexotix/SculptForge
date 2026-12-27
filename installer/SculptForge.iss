; SculptForge Windows x64 Installer Script (Inno Setup 6 / 7)
; Built via CMake target: cmake --build --preset release --target installer_windows

#ifndef AppVersion
  #error Build with the installer_windows CMake target to supply AppVersion
#endif
#ifndef StageDir
  #define StageDir "..\out\package\SculptForge"
#endif
#ifndef OutputDir
  #define OutputDir "..\out\installer"
#endif
#ifndef IconFile
  #define IconFile "..\resources\sculptforge.ico"
#endif

[Setup]
AppId={{8E9A74F6-5B4B-4F3D-9D90-6C21A5E6D82B}
AppName=SculptForge
AppVersion={#AppVersion}
VersionInfoVersion={#AppVersion}.0
AppVerName=SculptForge {#AppVersion}
AppPublisher=SculptForge Studio
AppPublisherURL=https://github.com/outlawexotix/SculptForge
AppSupportURL=https://github.com/outlawexotix/SculptForge/issues
AppUpdatesURL=https://github.com/outlawexotix/SculptForge/releases
DefaultDirName={autopf}\SculptForge
DefaultGroupName=SculptForge
AllowNoIcons=yes
LicenseFile={#StageDir}\licenses\NOTICE.txt
OutputDir={#OutputDir}
OutputBaseFilename=SculptForge-Setup-{#AppVersion}-x64
SetupIconFile={#IconFile}
UninstallDisplayIcon={app}\SculptForge.exe
Compression=lzma2/max
SolidCompression=yes
WizardStyle=modern
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
; Per-user default allows seamless UAC-free live updates; user can opt into all-users in interactive mode.
PrivilegesRequired=lowest
PrivilegesRequiredOverridesAllowed=dialog
CloseApplications=yes
CloseApplicationsFilter=SculptForge.exe
RestartApplications=yes
ChangesAssociations=yes
DisableProgramGroupPage=yes

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"
Name: "assoc_sforge"; Description: "Associate .sforge project files with SculptForge"; GroupDescription: "File Associations:"

[Files]
Source: "{#StageDir}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{autoprograms}\SculptForge"; Filename: "{app}\SculptForge.exe"
Name: "{autodesktop}\SculptForge"; Filename: "{app}\SculptForge.exe"; Tasks: desktopicon

[Registry]
Root: HKA; Subkey: "Software\Classes\.sforge"; ValueType: string; ValueName: ""; ValueData: "SculptForge.Project"; Flags: uninsdeletevalue; Tasks: assoc_sforge
Root: HKA; Subkey: "Software\Classes\SculptForge.Project"; ValueType: string; ValueName: ""; ValueData: "SculptForge 3D Sculpt Project"; Flags: uninsdeletekey; Tasks: assoc_sforge
Root: HKA; Subkey: "Software\Classes\SculptForge.Project\DefaultIcon"; ValueType: string; ValueName: ""; ValueData: "{app}\SculptForge.exe,0"; Tasks: assoc_sforge
Root: HKA; Subkey: "Software\Classes\SculptForge.Project\shell\open\command"; ValueType: string; ValueName: ""; ValueData: """{app}\SculptForge.exe"" ""%1"""; Tasks: assoc_sforge

[Run]
Filename: "{app}\SculptForge.exe"; Description: "{cm:LaunchProgram,SculptForge}"; Flags: nowait postinstall skipifsilent
