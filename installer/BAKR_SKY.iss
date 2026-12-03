; Installateur Windows de BAKR SKY Compressor (Inno Setup 6)
#define AppName "BAKR SKY Compressor"
#define AppVersion "1.0.0"

[Setup]
AppId={{6E2B1C4A-7F3D-4B8E-9A51-B4C5D2E8F1A7}
AppName={#AppName}
AppVersion={#AppVersion}
AppPublisher=BAKR Audio
DefaultDirName={commoncf64}\VST3
DisableDirPage=yes
DisableProgramGroupPage=yes
DisableReadyPage=no
OutputDir=..\dist
OutputBaseFilename=BAKR_SKY_Compressor_Setup
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
UninstallDisplayName={#AppName}
UninstallFilesDir={commoncf64}\BAKR Audio\Uninstall\BAKR SKY
Compression=lzma2
SolidCompression=yes
WizardStyle=modern

[Languages]
Name: "fr"; MessagesFile: "compiler:Languages\French.isl"

[Files]
Source: "..\dist\BAKR SKY Compressor.vst3\*"; DestDir: "{commoncf64}\VST3\BAKR SKY Compressor.vst3"; Flags: recursesubdirs createallsubdirs ignoreversion

[UninstallDelete]
Type: filesandordirs; Name: "{commoncf64}\VST3\BAKR SKY Compressor.vst3"

[Messages]
fr.FinishedLabel=BAKR SKY Compressor est installé dans C:\Program Files\Common Files\VST3.%n%nDans FL Studio : Options > Manage plugins > Find more plugins, puis cherche « BAKR SKY ».
