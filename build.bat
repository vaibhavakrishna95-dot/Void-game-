@echo off
setlocal
if not exist build mkdir build

echo [1/4] Compiling C11 Core Engine...
gcc -std=c11 -O2 -Wall -Wextra -Isrc -c src/core/vp_math.c -o build/vp_math.o || exit /b 1
gcc -std=c11 -O2 -Wall -Wextra -Isrc -c src/core/vp_oled.c -o build/vp_oled.o || exit /b 1
gcc -std=c11 -O2 -Wall -Wextra -Isrc -c src/core/vp_audio.c -o build/vp_audio.o || exit /b 1
gcc -std=c11 -O2 -Wall -Wextra -Isrc -c src/core/vp_save.c -o build/vp_save.o || exit /b 1

echo [2/4] Compiling C++14 Game Systems...
g++ -std=c++14 -O2 -Wall -Wextra -Isrc -c src/game/vp_engine.cpp -o build/vp_engine.o || exit /b 1

echo [3/4] Compiling Win32 Console Shell...
g++ -std=c++14 -O2 -Wall -Wextra -Isrc -c src/platform/vp_console_shell.cpp -o build/vp_console_shell.o || exit /b 1
g++ -std=c++14 -O2 -Wall -Wextra -Isrc -c src/platform/vp_main_win32.cpp -o build/vp_main_win32.o || exit /b 1

echo [4/4] Linking VoidPulseOLED.exe...
g++ -mwindows build/vp_math.o build/vp_oled.o build/vp_audio.o build/vp_save.o build/vp_engine.o build/vp_console_shell.o build/vp_main_win32.o -o build/VoidPulseOLED.exe -static-libgcc -static-libstdc++ -lgdi32 -lwinmm -luser32 -lkernel32 || exit /b 1

echo Build succeeded: build\VoidPulseOLED.exe
