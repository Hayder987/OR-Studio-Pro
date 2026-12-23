; OR Studio Pro v1.0.0 — Inno Setup 6 Windows Installer Script
; Developer: hayder ali (hayderbd4290@gmail.com, Bangladesh)
; Package ID: com.hayderali.orstudiopro
; Copyright (C) 2026 hayder ali. All rights reserved.
;
; Build after staging dist\ORStudioPro-portable\:
;   "C:\Users\hayde\AppData\Local\Programs\Inno Setup 6\ISCC.exe" packaging\ORStudioPro.iss

#define MyAppName "OR Studio Pro"
#define MyAppVersion "1.0.0"
#define MyAppPublisher "hayder ali"
#define MyAppURL "https://github.com/Hayder987/OR-Studio-Pro"
#define MyAppExeName "ORStudioPro.exe"
#define MyAppAssocName "OR Studio Pro Project"
#define MyAppAssocExt ".orsp"
#define MyAppAssocKey "ORStudioPro.Project"

[Setup]
AppId={{E7C9F4B2-4F58-4B1C-9D31-A2B60C5E1A90}
AppName={#MyAppName}
AppVersion={#MyAppVersion}
AppVerName={#MyAppName} v{#MyAppVersion}
AppPublisher={#MyAppPublisher}
AppPublisherURL={#MyAppURL}
AppSupportURL={#MyAppURL}
AppUpdatesURL={#MyAppURL}
AppContact=hayderbd4290@gmail.com
AppCopyright=Copyright (C) 2026 hayder ali. All rights reserved.
DefaultDirName={autopf}\{#MyAppName}
DefaultGroupName={#MyAppName}
ChangesAssociations=yes
DisableProgramGroupPage=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=lowest
PrivilegesRequiredOverridesAllowed=dialog
LicenseFile=..\THIRD_PARTY_NOTICES.md
SetupIconFile=..\resources\icons\or_studio_pro.ico
UninstallDisplayIcon={app}\{#MyAppExeName}
OutputDir=..\dist
OutputBaseFilename=ORStudioPro-Setup-{#MyAppVersion}-x64
Compression=lzma2/max
SolidCompression=yes
WizardStyle=modern
VersionInfoVersion=1.0.0.0
VersionInfoCompany={#MyAppPublisher}
VersionInfoDescription={#MyAppName} Installer
VersionInfoProductName={#MyAppName}
VersionInfoProductVersion={#MyAppVersion}

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked
Name: "associateorsp"; Description: "Associate .orsp project files with {#MyAppName}"; GroupDescription: "File associations:"

[Files]
Source: "..\dist\ORStudioPro-portable\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs

[Registry]
Root: HKA; Subkey: "Software\Classes\{#MyAppAssocExt}\OpenWithProgids"; ValueType: string; ValueName: "{#MyAppAssocKey}"; ValueData: ""; Flags: uninsdeletevalue; Tasks: associateorsp
Root: HKA; Subkey: "Software\Classes\{#MyAppAssocKey}"; ValueType: string; ValueName: ""; ValueData: "{#MyAppAssocName}"; Flags: uninsdeletekey; Tasks: associateorsp
Root: HKA; Subkey: "Software\Classes\{#MyAppAssocKey}\DefaultIcon"; ValueType: string; ValueName: ""; ValueData: "{app}\{#MyAppExeName},0"; Tasks: associateorsp
Root: HKA; Subkey: "Software\Classes\{#MyAppAssocKey}\shell\open\command"; ValueType: string; ValueName: ""; ValueData: """{app}\{#MyAppExeName}"" ""%1"""; Tasks: associateorsp
Root: HKA; Subkey: "Software\Classes\Applications\{#MyAppExeName}\SupportedTypes"; ValueType: string; ValueName: ".orsp"; ValueData: ""; Tasks: associateorsp

[Icons]
Name: "{autoprograms}\{#MyAppName}"; Filename: "{app}\{#MyAppExeName}"; IconFilename: "{app}\{#MyAppExeName}"
Name: "{autodesktop}\{#MyAppName}"; Filename: "{app}\{#MyAppExeName}"; IconFilename: "{app}\{#MyAppExeName}"; Tasks: desktopicon

[Run]
Filename: "{app}\{#MyAppExeName}"; Description: "{cm:LaunchProgram,{#StringChange(MyAppName, '&', '&&')}}"; Flags: nowait postinstall skipifsilent
