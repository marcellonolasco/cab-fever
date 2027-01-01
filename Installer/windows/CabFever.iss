; Inno Setup 6. Chamado com /DAppVersion=... /DRelease=<pasta Release do build>
#ifndef AppVersion
  #define AppVersion "1.0.0"
#endif
#ifndef Release
  #define Release "..\..\build\CabFever_artefacts\Release"
#endif

[Setup]
AppId={{6B0E5C1A-3F0B-4C57-9E0C-CABFE7E20001}
AppName=Cab Fever
AppVersion={#AppVersion}
AppPublisher=Marcello Nolasco
AppPublisherURL=https://github.com/marcellonolasco/cab-fever
AppCopyright=Copyright (C) 2027 Marcello Nolasco
InfoBeforeFile=notice.txt
DefaultDirName={autopf}\Cab Fever
DefaultGroupName=Cab Fever
DisableProgramGroupPage=yes
; 10.0.22000 = Windows 11
MinVersion=10.0.22000
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
OutputBaseFilename=Cab-Fever-{#AppVersion}-Windows
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
UninstallDisplayName=Cab Fever

[Languages]
Name: "en"; MessagesFile: "compiler:Default.isl"
Name: "pt"; MessagesFile: "compiler:Languages\Portuguese.isl"
Name: "ptbr"; MessagesFile: "compiler:Languages\BrazilianPortuguese.isl"

[Components]
Name: "vst3"; Description: "VST3"; Types: full compact custom
Name: "app"; Description: "App (without a DAW)"; Types: full custom

[Files]
Source: "{#Release}\VST3\Cab Fever.vst3\*"; DestDir: "{commoncf64}\VST3\Cab Fever.vst3"; Components: vst3; Flags: recursesubdirs createallsubdirs ignoreversion
Source: "{#Release}\Standalone\Cab Fever.exe"; DestDir: "{app}"; Components: app; Flags: ignoreversion

Source: "..\..\LICENSE"; DestDir: "{app}"; DestName: "LICENSE.txt"; Flags: ignoreversion
Source: "..\..\THIRD-PARTY.txt"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{group}\Cab Fever"; Filename: "{app}\Cab Fever.exe"; Components: app
