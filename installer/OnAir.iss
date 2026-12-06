#define OnAirVersion "0.1.0"

[Setup]
AppId={{6C2F9D9E-4A8B-4C1E-9F3A-0D6B7C5E2A41}
AppName=OnAir
AppVersion={#OnAirVersion}
AppVerName=OnAir {#OnAirVersion}
AppPublisher=OnAir
DefaultDirName={autopf}\OnAir
DefaultGroupName=OnAir
DisableProgramGroupPage=yes
OutputDir=Output
OutputBaseFilename=OnAir-Setup-{#OnAirVersion}
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
PrivilegesRequired=lowest
PrivilegesRequiredOverridesAllowed=dialog
UninstallDisplayIcon={app}\OnAir.exe
UninstallDisplayName=OnAir
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
VersionInfoVersion={#OnAirVersion}.0

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked
Name: "openvbcable"; Description: "Open the VB-CABLE download page (virtual microphone)"; GroupDescription: "Virtual microphone:"; Flags: unchecked

[Files]
Source: "..\build\OnAir_artefacts\Release\OnAir.exe"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{group}\OnAir"; Filename: "{app}\OnAir.exe"
Name: "{group}\{cm:UninstallProgram,OnAir}"; Filename: "{uninstallexe}"
Name: "{autodesktop}\OnAir"; Filename: "{app}\OnAir.exe"; Tasks: desktopicon

[Run]
Filename: "https://vb-audio.com/Cable/"; Flags: shellexec nowait; Tasks: openvbcable
Filename: "{app}\OnAir.exe"; Description: "{cm:LaunchProgram,OnAir}"; Flags: nowait postinstall skipifsilent
