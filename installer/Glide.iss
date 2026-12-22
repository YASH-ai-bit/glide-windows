#define Repo "https://github.com/YASH-ai-bit/glide-windows"

[Setup]
; Keep the ID stable so later releases upgrade the same installation.
AppId=YASH-ai-bit.Glide
AppName=Glide
AppVersion={#AppVersion}
AppPublisher=YASH-ai-bit
AppPublisherURL={#Repo}
AppSupportURL={#Repo}/issues
AppUpdatesURL={#Repo}/releases/latest
VersionInfoVersion={#AppVersion}.0
VersionInfoDescription=Glide Setup
MinVersion=10.0.22000
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=lowest
DefaultDirName={localappdata}\Programs\Glide
DisableProgramGroupPage=yes
UninstallDisplayIcon={app}\Glide.exe
SetupIconFile=..\native\glide.ico
AppMutex=Local\Glide.NativeAppSwipes
WizardStyle=modern
OutputDir=..\artifacts\release
OutputBaseFilename=Glide-Setup-x64

[Messages]
SetupAppRunningError=Glide is running. Right-click its tray icon and choose Quit, then click OK to continue.
UninstallAppRunningError=Glide is running. Right-click its tray icon and choose Quit, then click OK to continue.

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked

[Files]
Source: "..\artifacts\native\Glide.exe"; DestDir: "{app}"

[Icons]
Name: "{userprograms}\Glide"; Filename: "{app}\Glide.exe"
Name: "{userdesktop}\Glide"; Filename: "{app}\Glide.exe"; Tasks: desktopicon

[Run]
Filename: "{app}\Glide.exe"; Description: "{cm:LaunchProgram,Glide}"; Flags: nowait postinstall skipifsilent
