#define Product "KEYLESS"
#define Root "..\out-msvc\Keyless_artefacts\Release"
[Setup]
AppId=KEYLESS.Audio.Win64
AppName=KEYLESS
AppVersion=0.7.0
VersionInfoVersion=0.7.0.1
AppPublisher=HelloBEATCoin
AppPublisherURL=https://github.com/HelloBEATCoin/KEYLESS
DefaultDirName={autopf}\KEYLESS
DisableDirPage=yes
DisableProgramGroupPage=yes
UsePreviousAppDir=no
ArchitecturesAllowed=x64
ArchitecturesInstallIn64BitMode=x64
MinVersion=10.0
PrivilegesRequired=admin
WizardStyle=modern
DisableWelcomePage=no
OutputDir=..\dist
OutputBaseFilename=KEYLESS-0.7.0-Windows-x64-Setup
Compression=lzma2
SolidCompression=yes
UninstallDisplayIcon={app}\KEYLESS.exe
CloseApplications=no
RestartApplications=no
[Languages]
Name: "en"; MessagesFile: "compiler:Default.isl"
#if FileExists(AddBackslash(CompilerPath) + "Languages\Korean.isl")
Name: "ko"; MessagesFile: "compiler:Languages\Korean.isl"
#endif
[Files]
Source: "{#Root}\Standalone\KEYLESS.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#Root}\VST3\KEYLESS.vst3\*"; DestDir: "{commoncf}\VST3\KEYLESS.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "..\dist\Source.zip"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\LICENSE"; DestDir: "{app}"; DestName: "LICENSE.txt"; Flags: ignoreversion
Source: "..\licenses\*"; DestDir: "{app}\licenses"; Flags: ignoreversion recursesubdirs
Source: "QuickStart.txt"; DestDir: "{app}"; Flags: ignoreversion
[Icons]
Name: "{commonprograms}\KEYLESS\KEYLESS"; Filename: "{app}\KEYLESS.exe"
Name: "{commonprograms}\KEYLESS\Quick Start"; Filename: "{app}\QuickStart.txt"
[Code]
function PrepareToInstall(var NeedsRestart: Boolean): String;
var
  Bundle: String;
begin
  Result := '';
  Bundle := ExpandConstant('{commoncf}\VST3\KEYLESS.vst3');
  if not RegKeyExists(HKLM64, 'Software\Microsoft\Windows\CurrentVersion\Uninstall\KEYLESS.Audio.Win64_is1') and
    (DirExists(Bundle) or FileExists(Bundle) or DirExists(ExpandConstant('{app}'))) then
  begin
    if ActiveLanguage = 'ko' then
      Result := '기존 KEYLESS가 있습니다. 수동 설치한 KEYLESS.vst3 또는 프로그램 폴더를 다른 위치로 옮긴 뒤 다시 시도하세요.'
    else
      Result := 'Move the existing manual KEYLESS.vst3 or KEYLESS program folder to a backup location and retry.';
  end;
end;
