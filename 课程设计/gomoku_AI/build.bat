@echo off
chcp 65001 >nul
cd /d "%~dp0"

echo ========================================
echo  Gomoku AI  -  build
echo ========================================
echo.

echo [1/2] console version  (gomoku_console.exe)
gcc -std=c11 -O2 -o gomoku_console.exe board.c eval.c move.c search.c vcf.c game.c main.c
if errorlevel 1 goto fail

echo [2/2] GUI version      (gomoku_gui.exe)
gcc -std=c11 -O2 -o gomoku_gui.exe gui_main.c board.c eval.c move.c search.c vcf.c ^
    -I third_party\raylib\include ^
    third_party\raylib\lib\libraylib.a -lopengl32 -lgdi32 -lwinmm
if errorlevel 1 goto fail

echo.
echo Build OK.
echo   run console : gomoku_console.exe
echo   run GUI     : gomoku_gui.exe
echo.
pause
exit /b 0

:fail
echo.
echo Build FAILED. See the messages above.
pause
exit /b 1
