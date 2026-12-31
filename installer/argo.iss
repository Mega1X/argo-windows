; Argo's installer for Windows (Inno Setup 6). It installs for the person running it, with no administrator prompt,
; into %LOCALAPPDATA%\Programs\Argo, and registers Argo with Windows as a browser: Windows' Default apps then lists it,
; which Set as Default Browser opens. Argo's own data stays in %LOCALAPPDATA%\Argo, which uninstalling keeps.
;
; iscc /DArgoVersion=<version> /DBuildDir=<build\Release> /DOutputDir=<folder> installer\argo.iss

#ifndef ArgoVersion
  #define ArgoVersion "dev"
#endif
#ifndef BuildDir
  #define BuildDir "..\build\Release"
#endif
#ifndef OutputDir
  #define OutputDir "..\build\installer"
#endif

#define AppName "Argo"
#define ProgId "ArgoHTML"
#define ClientKey "Software\Clients\StartMenuInternet\Argo"

[Setup]
AppId={{6C3E2A4B-8F7D-4E5A-9B1C-0D2E3F4A5B6C}
AppName={#AppName}
AppVersion={#ArgoVersion}
AppPublisher=Argo
DefaultDirName={autopf}\{#AppName}
DefaultGroupName={#AppName}
DisableProgramGroupPage=yes
DisableDirPage=yes
PrivilegesRequired=lowest
PrivilegesRequiredOverridesAllowed=commandline
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
OutputDir={#OutputDir}
OutputBaseFilename=ArgoSetup
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
SetupIconFile=..\resources\win\argo.ico
UninstallDisplayIcon={app}\argo.exe
UninstallDisplayName={#AppName}
ChangesAssociations=yes
CloseApplications=yes

[Files]
; The build without what only its tests, debugging and the build itself use.
Source: "{#BuildDir}\*"; DestDir: "{app}"; Flags: recursesubdirs ignoreversion; \
  Excludes: "*.pdb,*.lib,*.exp,*.ilk,*_tests.exe,argocore_tests.exe,set_exe_icon.exe,CTestTestfile.cmake"

[Icons]
Name: "{autoprograms}\{#AppName}"; Filename: "{app}\argo.exe"

[Registry]
; The kind of link and page Argo opens.
Root: HKA; Subkey: "Software\Classes\{#ProgId}"; ValueType: string; ValueName: ""; ValueData: "Argo Document"; Flags: uninsdeletekey
Root: HKA; Subkey: "Software\Classes\{#ProgId}"; ValueType: string; ValueName: "FriendlyTypeName"; ValueData: "Argo Document"
Root: HKA; Subkey: "Software\Classes\{#ProgId}\Application"; ValueType: string; ValueName: "ApplicationName"; ValueData: "{#AppName}"
Root: HKA; Subkey: "Software\Classes\{#ProgId}\Application"; ValueType: string; ValueName: "ApplicationIcon"; ValueData: "{app}\argo.exe,0"
Root: HKA; Subkey: "Software\Classes\{#ProgId}\DefaultIcon"; ValueType: string; ValueName: ""; ValueData: "{app}\argo.exe,0"
Root: HKA; Subkey: "Software\Classes\{#ProgId}\shell\open\command"; ValueType: string; ValueName: ""; ValueData: """{app}\argo.exe"" ""%1"""
; Argo as a browser Windows knows.
Root: HKA; Subkey: "{#ClientKey}"; ValueType: string; ValueName: ""; ValueData: "{#AppName}"; Flags: uninsdeletekey
Root: HKA; Subkey: "{#ClientKey}\DefaultIcon"; ValueType: string; ValueName: ""; ValueData: "{app}\argo.exe,0"
Root: HKA; Subkey: "{#ClientKey}\shell\open\command"; ValueType: string; ValueName: ""; ValueData: """{app}\argo.exe"""
Root: HKA; Subkey: "{#ClientKey}\Capabilities"; ValueType: string; ValueName: "ApplicationName"; ValueData: "{#AppName}"
Root: HKA; Subkey: "{#ClientKey}\Capabilities"; ValueType: string; ValueName: "ApplicationDescription"; ValueData: "A calm, private browser."
Root: HKA; Subkey: "{#ClientKey}\Capabilities"; ValueType: string; ValueName: "ApplicationIcon"; ValueData: "{app}\argo.exe,0"
Root: HKA; Subkey: "{#ClientKey}\Capabilities\StartMenu"; ValueType: string; ValueName: "StartMenuInternet"; ValueData: "{#AppName}"
Root: HKA; Subkey: "{#ClientKey}\Capabilities\URLAssociations"; ValueType: string; ValueName: "http"; ValueData: "{#ProgId}"
Root: HKA; Subkey: "{#ClientKey}\Capabilities\URLAssociations"; ValueType: string; ValueName: "https"; ValueData: "{#ProgId}"
Root: HKA; Subkey: "{#ClientKey}\Capabilities\FileAssociations"; ValueType: string; ValueName: ".htm"; ValueData: "{#ProgId}"
Root: HKA; Subkey: "{#ClientKey}\Capabilities\FileAssociations"; ValueType: string; ValueName: ".html"; ValueData: "{#ProgId}"
Root: HKA; Subkey: "{#ClientKey}\Capabilities\FileAssociations"; ValueType: string; ValueName: ".xhtml"; ValueData: "{#ProgId}"
Root: HKA; Subkey: "Software\RegisteredApplications"; ValueType: string; ValueName: "{#AppName}"; ValueData: "{#ClientKey}\Capabilities"; Flags: uninsdeletevalue
; Open with: Argo is offered for pages.
Root: HKA; Subkey: "Software\Classes\.htm\OpenWithProgids"; ValueType: string; ValueName: "{#ProgId}"; ValueData: ""; Flags: uninsdeletevalue
Root: HKA; Subkey: "Software\Classes\.html\OpenWithProgids"; ValueType: string; ValueName: "{#ProgId}"; ValueData: ""; Flags: uninsdeletevalue

[Run]
Filename: "{app}\argo.exe"; Description: "Open Argo"; Flags: nowait postinstall skipifsilent

[Run]
; An update Restart to Update started opens Argo again once it has installed, and so does one Argo was opened during.
Filename: "{app}\argo.exe"; Parameters: "--after-update"; Flags: nowait; Check: Relaunch

[UninstallRun]
; Max's package identity and this PC's key for it, if Max was ever turned on.
Filename: "{app}\argo-identity.exe"; Parameters: "--remove"; Flags: runhidden waituntilterminated; RunOnceId: "ArgoModelRemove"

[Code]
function Relaunch: Boolean;
begin
  Result := (ExpandConstant('{param:relaunch|0}') = '1') or
            (WizardSilent and FileExists(ExpandConstant('{localappdata}\Argo\Updates\open-after')));
end;

procedure DeinitializeSetup;
begin
  DeleteFile(ExpandConstant('{localappdata}\Argo\Updates\open-after'));
end;
