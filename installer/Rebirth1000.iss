;
; Rebirth1000 - based on MzDebirth, created by Simon Moscrop
; Free software under the GNU AGPL v3; see LICENSE.
;
; The Windows installer: the standalone app, and the sample disks the 950 opens with.
;
;     .\build.ps1 -Release         builds the app, then this, into dist\
;
; build.ps1 passes the version read from CMakeLists.txt, so it is written down once, and
; where 950's disks are. Compiled by hand without them, the installer says 0.0.0 and
; looks for the disks beside this repository.
;
; Setup asks whether to install for everyone or just this user. Just me needs no
; administrator rights.
;
#ifndef AppVersion
  #define AppVersion "0.0.0"
#endif

#ifndef Disks
  #define Disks "..\..\Mz950\disks"
#endif

#define Artefacts "..\build\Rebirth1000_artefacts\Release"

[Setup]
; The installer's identity: never change it, or a new version installs beside the old one
; rather than upgrading it.
AppId={{6C2F8E5A-3B1D-4F7A-9E0C-8D4B2A1F5E73}
AppName=Rebirth1000
AppVersion={#AppVersion}
AppVerName=Rebirth1000 {#AppVersion}
AppPublisher=Simon Moscrop
AppPublisherURL=https://github.com/w33nie/Rebirth1000-DAW
AppSupportURL=https://github.com/w33nie/Rebirth1000-DAW/issues
AppUpdatesURL=https://github.com/w33nie/Rebirth1000-DAW/releases
AppCopyright=Created by Simon Moscrop
VersionInfoVersion={#AppVersion}
VersionInfoCopyright=Created by Simon Moscrop
VersionInfoCompany=Simon Moscrop

DefaultDirName={autopf}\Rebirth1000
DefaultGroupName=Rebirth1000
DisableProgramGroupPage=yes
LicenseFile=..\LICENSE

PrivilegesRequired=admin
PrivilegesRequiredOverridesAllowed=dialog commandline

ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0

OutputDir=..\dist
OutputBaseFilename=Rebirth1000-{#AppVersion}-win64-Setup
Compression=lzma2
SolidCompression=yes
SetupIconFile={#Artefacts}\..\JuceLibraryCode\icon.ico
WizardStyle=modern
UninstallDisplayIcon={app}\Rebirth1000.exe
UninstallDisplayName=Rebirth1000 {#AppVersion}

CloseApplications=yes

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked

[Files]
Source: "{#Artefacts}\Standalone\Rebirth1000.exe"; DestDir: "{app}"; Flags: ignoreversion
; The app opens the drums from here, and LOAD DISK starts here.
Source: "{#Disks}\*.hfe"; DestDir: "{app}\disks"; Flags: ignoreversion
Source: "{#Crt}\*.dll"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\LICENSE"; DestDir: "{app}"; DestName: "LICENSE.txt"; Flags: ignoreversion

[Icons]
Name: "{autoprograms}\Rebirth1000"; Filename: "{app}\Rebirth1000.exe"
Name: "{autodesktop}\Rebirth1000"; Filename: "{app}\Rebirth1000.exe"; Tasks: desktopicon

[Run]
Filename: "{app}\Rebirth1000.exe"; Description: "{cm:LaunchProgram,Rebirth1000}"; Flags: nowait postinstall skipifsilent unchecked
