CC = gcc
CXX = g++
CFLAGS = -std=c11 -O2 -Wall -Wextra -Isrc
CXXFLAGS = -std=c++14 -O2 -Wall -Wextra -Isrc
LDFLAGS = -static-libgcc -static-libstdc++ -lgdi32 -lwinmm -luser32 -lkernel32

CORE_OBJS = build/vp_math.o build/vp_oled.o build/vp_audio.o build/vp_save.o
GAME_OBJS = build/vp_engine.o
PLAT_OBJS = build/vp_console_shell.o build/vp_main_win32.o

all: build/VoidPulseOLED.exe

build/vp_math.o: src/core/vp_math.c src/core/vp_math.h src/core/vp_types.h
	$(CC) $(CFLAGS) -c src/core/vp_math.c -o $@

build/vp_oled.o: src/core/vp_oled.c src/core/vp_oled.h src/core/vp_math.h src/core/vp_types.h
	$(CC) $(CFLAGS) -c src/core/vp_oled.c -o $@

build/vp_audio.o: src/core/vp_audio.c src/core/vp_audio.h src/core/vp_types.h
	$(CC) $(CFLAGS) -c src/core/vp_audio.c -o $@

build/vp_save.o: src/core/vp_save.c src/core/vp_save.h src/core/vp_types.h
	$(CC) $(CFLAGS) -c src/core/vp_save.c -o $@

build/vp_engine.o: src/game/vp_engine.cpp src/game/vp_engine.hpp src/game/vp_entities.hpp src/game/vp_sprites.hpp
	$(CXX) $(CXXFLAGS) -c src/game/vp_engine.cpp -o $@

build/vp_console_shell.o: src/platform/vp_console_shell.cpp src/platform/vp_console_shell.hpp
	$(CXX) $(CXXFLAGS) -c src/platform/vp_console_shell.cpp -o $@

build/vp_main_win32.o: src/platform/vp_main_win32.cpp
	$(CXX) $(CXXFLAGS) -c src/platform/vp_main_win32.cpp -o $@

build/VoidPulseOLED.exe: $(CORE_OBJS) $(GAME_OBJS) $(PLAT_OBJS)
	$(CXX) -mwindows $^ -o $@ $(LDFLAGS)

test: $(CORE_OBJS) $(GAME_OBJS) build/vp_console_shell.o tests/test_voidpulse.cpp
	$(CXX) $(CXXFLAGS) tests/test_voidpulse.cpp $(CORE_OBJS) $(GAME_OBJS) build/vp_console_shell.o -o build/test_voidpulse.exe $(LDFLAGS)
	build/test_voidpulse.exe

clean:
	del /Q build\*.o build\*.exe build\*.dat 2>NUL
