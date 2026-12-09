# Makefile unico para Windows (w64devkit), Linux e macOS: detecta o sistema sozinho.
#   make        compila o jogo
#   make run    compila e abre
#   make test   compila e roda os testes (sem janela)
#   make clean  apaga o que foi compilado
# O que instalar em cada sistema esta no README.md.

CC      ?= gcc
CXX     ?= g++
CFLAGS  = -std=gnu11 -Wall -Wextra -O2 -Isrc -Ithird_party/miniaudio
# glm (C++, third_party/glm) e a ponte src/anim.cpp; GL/glut.h de third_party/glm aponta
# para a freeglut. Compilados sem os nossos avisos (-Wall): o glm e codigo de terceiros.
CXXFLAGS = -O2 -Isrc -Ithird_party/glm
LDFLAGS  =

ifeq ($(OS),Windows_NT)
    # Windows: freeglut estatica do repositorio (sem DLL) + bibliotecas do Windows
    PLATFORM = Windows
    EXE      = .exe
    CFLAGS  += -Ithird_party/freeglut/include -DFREEGLUT_STATIC
    CXXFLAGS += -Ithird_party/freeglut/include -DFREEGLUT_STATIC
    LDFLAGS  = -static-libstdc++ -static-libgcc    # sem depender das DLLs do C++
    LDLIBS   = third_party/freeglut/lib/libfreeglut_static.a -lopengl32 -lglu32 -lgdi32 -lwinmm
else
    UNAME_S := $(shell uname -s)
    EXE      =
    ifeq ($(UNAME_S),Darwin)
        # macOS: GLUT e OpenGL do sistema; CoreAudio e companhia para a miniaudio
        PLATFORM = macOS
        CC       = cc
        CXX      = c++
        LDLIBS   = -framework GLUT -framework OpenGL \
                   -framework CoreFoundation -framework CoreAudio -framework AudioToolbox -lm -lpthread
    else
        # Linux: freeglut do sistema (pacote freeglut3-dev / freeglut-devel); a miniaudio
        # precisa de pthread e dl
        PLATFORM = Linux
        LDLIBS   = -lglut -lGLU -lGL -lm -lpthread -ldl
    endif
endif

TARGET  = jogo$(EXE)
SRC     = $(wildcard src/*.c)
OBJ     = $(SRC:.c=.o) src/anim.o third_party/glm/glm.o third_party/miniaudio/miniaudio.o

all: $(TARGET)

# liga com o compilador de C++, que traz a biblioteca padrao do C++ que o glm usa
$(TARGET): $(OBJ)
	$(CXX) $(LDFLAGS) -o $@ $(OBJ) $(LDLIBS)

src/%.o: src/%.c src/game.h src/platform.h
	$(CC) $(CFLAGS) -c $< -o $@

src/anim.o: src/anim.cpp src/anim.h src/platform.h third_party/glm/glm.h
	$(CXX) $(CXXFLAGS) -c $< -o $@

third_party/glm/glm.o: third_party/glm/glm.cpp third_party/glm/glm.h
	$(CXX) $(CXXFLAGS) -c $< -o $@

# miniaudio (biblioteca de terceiros): compilada a parte, sem os nossos avisos (-Wall)
third_party/miniaudio/miniaudio.o: third_party/miniaudio/miniaudio.c third_party/miniaudio/miniaudio.h
	$(CC) -O2 -c $< -o $@

run: $(TARGET)
	./$(TARGET)

# ---------- testes: rodam sem janela, sem som e sem placa de video ----------
GAME_SRC  = src/collision.c src/level.c src/scenery.c src/settings.c tests/audio_stub.c
TEST_LIBS = -lm

test:
	@echo "Testando em $(PLATFORM)"
	$(CC) $(CFLAGS) -o tests/test_collision$(EXE) tests/test_collision.c $(GAME_SRC) $(TEST_LIBS)
	./tests/test_collision$(EXE)
	$(CC) $(CFLAGS) -o tests/test_weapon$(EXE) tests/test_weapon.c src/weapon.c src/player.c $(GAME_SRC) $(TEST_LIBS)
	./tests/test_weapon$(EXE)
	$(CC) $(CFLAGS) -o tests/test_ai$(EXE) tests/test_ai.c src/enemy_ai.c src/weapon.c $(GAME_SRC) $(TEST_LIBS)
	./tests/test_ai$(EXE)
	$(CC) $(CFLAGS) -o tests/test_door$(EXE) tests/test_door.c src/door.c src/enemy_ai.c src/weapon.c src/player.c $(GAME_SRC) $(TEST_LIBS)
	./tests/test_door$(EXE)
	$(CC) $(CFLAGS) -o tests/test_levels$(EXE) tests/test_levels.c src/progress.c src/enemy_ai.c src/weapon.c $(GAME_SRC) $(TEST_LIBS)
	./tests/test_levels$(EXE)
	$(CC) $(CFLAGS) -o tests/test_settings$(EXE) tests/test_settings.c src/progress.c src/player.c src/enemy_ai.c src/weapon.c $(GAME_SRC) $(TEST_LIBS)
	./tests/test_settings$(EXE)
	$(CC) $(CFLAGS) -o tests/test_scenery$(EXE) tests/test_scenery.c src/enemy_ai.c src/weapon.c $(GAME_SRC) $(TEST_LIBS)
	./tests/test_scenery$(EXE)
	$(CC) $(CFLAGS) -o tests/test_models$(EXE) tests/test_models.c src/model.c src/texture.c src/scenery.c $(TEST_LIBS)
	./tests/test_models$(EXE)

clean:
	rm -f src/*.o third_party/glm/glm.o third_party/miniaudio/miniaudio.o $(TARGET) tests/test_collision$(EXE) \
	      tests/test_weapon$(EXE) tests/test_ai$(EXE) tests/test_door$(EXE) tests/test_levels$(EXE) \
	      tests/test_scenery$(EXE) tests/test_models$(EXE) tests/test_settings$(EXE)

.PHONY: all run test clean
