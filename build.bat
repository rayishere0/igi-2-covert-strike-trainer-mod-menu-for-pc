@echo off
REM build.bat — build IGI2Trainer.exe with MSVC (cl.exe).
REM Run from a "Developer Command Prompt for VS" (or any prompt where
REM cl.exe is on PATH), from this directory:
REM
REM     build.bat
REM
REM Produces IGI2Trainer.exe (32-bit) in this directory.  No external
REM dependencies — plain Win32 API only.
REM
REM If cl.exe is not on PATH, run the "Developer Command Prompt" from
REM the Start Menu (Visual Studio -> Tools), or call vcvarsall.bat first:
REM     "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvarsall.bat" x86

setlocal
where cl.exe >nul 2>nul
if errorlevel 1 (
    echo ERROR: cl.exe not found. Run this from a Developer Command Prompt,
    echo or call vcvarsall.bat x86 first. See the header of build.bat.
    exit /b 1
)

cl.exe /nologo /O2 /MT /W3 /D_WIN32_WINNT=0x0601 /DWIN32_LEAN_AND_MEAN ^
    /Fe:IGI2Trainer.exe main.cpp trainer.cpp ^
    user32.lib gdi32.lib /link /SUBSYSTEM:WINDOWS

if errorlevel 1 (
    echo BUILD FAILED.
    exit /b 1
)

echo.
echo Built IGI2Trainer.exe (32-bit). Drop it in the IGI 2 game directory
echo next to igi2.exe, run the game, then run the trainer.
endlocal
