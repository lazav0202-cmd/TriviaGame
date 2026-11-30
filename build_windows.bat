@echo off
rem Builds the game on Windows with MSYS2 and puts everything needed into the "dist" folder.
rem Requirements: MSYS2 installed in C:\msys64 with the packages listed in README.md.
rem Double-click this file; afterwards open dist\TriviaGame.exe.

set MSYS=C:\msys64
if not exist "%MSYS%\msys2_shell.cmd" (
  echo MSYS2 was not found in %MSYS%. Install it from https://www.msys2.org first.
  pause
  exit /b 1
)

"%MSYS%\msys2_shell.cmd" -ucrt64 -defterm -no-start -here -c "cd src && g++ -std=c++20 -O2 main.cpp speech.cpp -o ../TriviaGame.exe -mwindows $(pkg-config --cflags --libs raylib) && cd .. && mkdir -p dist && cp TriviaGame.exe dist/ && ldd TriviaGame.exe | grep /ucrt64/ | awk '{print $3}' | xargs -I{} cp {} dist/"

if exist dist\TriviaGame.exe (
  echo.
  echo Done. Start the game with dist\TriviaGame.exe
) else (
  echo.
  echo The build failed. See the messages above.
)
pause
