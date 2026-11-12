; Inno Setup script: builds dist\ModSynth_v8_3_Paste_Setup.exe (VST3 for all users + standalone app).
; Run build_windows.bat first. Compile with:  ISCC.exe installer_windows.iss
[Setup]
AppName=ModSynth_v8_3_Paste
AppVersion=0.8.0
AppPublisher=MyCompany
DefaultDirName={autopf}\ModSynth_v8_3_Paste
DefaultGroupName=ModSynth_v8_3_Paste
OutputDir=dist
OutputBaseFilename=ModSynth_v8_3_Paste_Setup
Compression=lzma
SolidCompression=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
UninstallDisplayIcon={app}\ModSynth_v8_3_Paste.exe

[Files]
Source: "build\ModSynth_v8_3_Paste_artefacts\Release\VST3\ModSynth_v8_3_Paste.vst3\*"; DestDir: "{commoncf64}\VST3\ModSynth_v8_3_Paste.vst3"; Flags: recursesubdirs createallsubdirs ignoreversion
Source: "build\ModSynth_v8_3_Paste_artefacts\Release\Standalone\ModSynth_v8_3_Paste.exe"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{group}\ModSynth_v8_3_Paste"; Filename: "{app}\ModSynth_v8_3_Paste.exe"
Name: "{group}\Uninstall ModSynth_v8_3_Paste"; Filename: "{uninstallexe}"
