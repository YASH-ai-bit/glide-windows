#define Repo "https://github.com/YASH-ai-bit/glide-windows"
#define GlideMutex "Local\Glide.NativeAppSwipes"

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
AppMutex={#GlideMutex}
WizardStyle=modern
OutputDir=..\artifacts\release
OutputBaseFilename=Glide-Setup-x64

[Messages]
SetupAppRunningError=Glide is still running. Close its window or end Glide.exe in Task Manager, then click OK to retry.
UninstallAppRunningError=Glide is still running. Close its window or end Glide.exe in Task Manager, then click OK to retry.

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked

[Files]
Source: "..\artifacts\native\Glide.exe"; DestDir: "{app}"

[Icons]
Name: "{userprograms}\Glide"; Filename: "{app}\Glide.exe"
Name: "{userdesktop}\Glide"; Filename: "{app}\Glide.exe"; Tasks: desktopicon

[Run]
Filename: "{app}\Glide.exe"; Description: "{cm:LaunchProgram,Glide}"; Flags: nowait postinstall skipifsilent

[Code]
function OfferToCloseGlide: Boolean;
var
  Controls: HWND;
  Attempt: Integer;
begin
  Result := True;
  if not CheckForMutexes('{#GlideMutex}') then Exit;
  Controls := FindWindowByClassName('GlideNativeControls');
  if Controls = 0 then Exit;
  Result := SuppressibleMsgBox('Glide is running in the background. Save its settings and close it to continue?',
    mbConfirmation, MB_YESNO, IDNO) = IDYES;
  if not Result then Exit;

  { WM_CLOSE works with older standalone builds too. AppMutex remains the final check. }
  if not PostMessage(Controls, $0010, 0, 0) then Exit;
  for Attempt := 1 to 50 do begin
    if not CheckForMutexes('{#GlideMutex}') then Exit;
    Sleep(100);
  end;
end;

function InitializeSetup: Boolean;
begin
  Result := OfferToCloseGlide;
end;

function InitializeUninstall: Boolean;
begin
  Result := OfferToCloseGlide;
end;
