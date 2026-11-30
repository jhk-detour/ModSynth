@echo off
REM Builds ModSynth_v9_API for Windows (VST3 + Standalone), and an installer if Inno Setup is installed.
REM Needs: Visual Studio 2022 (or Build Tools) with the "Desktop development with C++" workload,
REM        CMake 3.22+, and Git (CMake downloads JUCE with it).
REM Optional: Inno Setup 6 (https://jrsoftware.org/isinfo.php) for the installer.
REM Run this from the ModSynth_v9_API folder, in a normal Command Prompt.

cmake -B build -G "Visual Studio 17 2022" -A x64 -DCOPY_AFTER_BUILD=OFF -DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreaded
if errorlevel 1 goto :fail

cmake --build build --config Release --parallel
if errorlevel 1 goto :fail

echo.
echo Build finished. Your files:
echo   VST3:        build\ModSynth_v9_API_artefacts\Release\VST3\ModSynth_v9_API.vst3
echo   Standalone:  build\ModSynth_v9_API_artefacts\Release\Standalone\ModSynth_v9_API.exe

if exist "%ProgramFiles(x86)%\Inno Setup 6\ISCC.exe" (
  "%ProgramFiles(x86)%\Inno Setup 6\ISCC.exe" installer_windows.iss
  echo   Installer:   dist\ModSynth_v9_API_Setup.exe
) else (
  echo.
  echo Inno Setup not found, so no installer was made. To install by hand, copy the whole
  echo ModSynth_v9_API.vst3 folder to C:\Program Files\Common Files\VST3 ^(needs administrator rights^),
  echo then rescan plugins in your DAW.
)
goto :eof

:fail
echo.
echo Build failed. Scroll up for the first "error" line and send it to Claude.
exit /b 1
