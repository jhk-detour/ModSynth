; Inno Setup script: builds dist\ModSynth_v9_Paste_Setup.exe (VST3 for all users + standalone app).
; Run build_windows.bat first. Compile with:  ISCC.exe installer_windows.iss
[Setup]
AppName=ModSynth_v9_Paste
AppVersion=0.9.0
AppPublisher=MyCompany
DefaultDirName={autopf}\ModSynth_v9_Paste
DefaultGroupName=ModSynth_v9_Paste
OutputDir=dist
OutputBaseFilename=ModSynth_v9_Paste_Setup
Compression=lzma
SolidCompression=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
UninstallDisplayIcon={app}\ModSynth_v9_Paste.exe

[Files]
Source: "Fonts\OFL.txt"; DestDir: "{app}"; DestName: "Font license (OFL).txt"; Flags: ignoreversion
Source: "build\ModSynth_v9_Paste_artefacts\Release\VST3\ModSynth_v9_Paste.vst3\*"; DestDir: "{commoncf64}\VST3\ModSynth_v9_Paste.vst3"; Flags: recursesubdirs createallsubdirs ignoreversion
Source: "build\ModSynth_v9_Paste_artefacts\Release\Standalone\ModSynth_v9_Paste.exe"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{group}\ModSynth_v9_Paste"; Filename: "{app}\ModSynth_v9_Paste.exe"
Name: "{group}\Uninstall ModSynth_v9_Paste"; Filename: "{uninstallexe}"
