; Inno Setup script: builds dist\ModSynth_v9_API_Setup.exe (VST3 for all users + standalone app).
; Run build_windows.bat first. Compile with:  ISCC.exe installer_windows.iss
[Setup]
AppName=ModSynth_v9_API
AppVersion=0.9.0
AppPublisher=MyCompany
DefaultDirName={autopf}\ModSynth_v9_API
DefaultGroupName=ModSynth_v9_API
OutputDir=dist
OutputBaseFilename=ModSynth_v9_API_Setup
Compression=lzma
SolidCompression=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
UninstallDisplayIcon={app}\ModSynth_v9_API.exe

[Files]
Source: "Fonts\OFL.txt"; DestDir: "{app}"; DestName: "Font license (OFL).txt"; Flags: ignoreversion
Source: "build\ModSynth_v9_API_artefacts\Release\VST3\ModSynth_v9_API.vst3\*"; DestDir: "{commoncf64}\VST3\ModSynth_v9_API.vst3"; Flags: recursesubdirs createallsubdirs ignoreversion
Source: "build\ModSynth_v9_API_artefacts\Release\Standalone\ModSynth_v9_API.exe"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{group}\ModSynth_v9_API"; Filename: "{app}\ModSynth_v9_API.exe"
Name: "{group}\Uninstall ModSynth_v9_API"; Filename: "{uninstallexe}"
