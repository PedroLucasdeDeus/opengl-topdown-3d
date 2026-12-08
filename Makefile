CC      ?= gcc
CFLAGS  = -std=gnu11 -Wall -Wextra -O2 -Isrc -Ithird_party/freeglut/include -Ithird_party/miniaudio -DFREEGLUT_STATIC
LDLIBS  = third_party/freeglut/lib/libfreeglut_static.a -lopengl32 -lglu32 -lgdi32 -lwinmm
TARGET  = jogo.exe
SRC     = $(wildcard src/*.c)
OBJ     = $(SRC:.c=.o) third_party/miniaudio/miniaudio.o

all: $(TARGET)

$(TARGET): $(OBJ)
	$(CC) -o $@ $(OBJ) $(LDLIBS)

src/%.o: src/%.c src/game.h
	$(CC) $(CFLAGS) -c $< -o $@

# miniaudio (biblioteca de terceiros): compilada a parte, sem os nossos avisos (-Wall)
third_party/miniaudio/miniaudio.o: third_party/miniaudio/miniaudio.c third_party/miniaudio/miniaudio.h
	$(CC) -O2 -c $< -o $@

run: $(TARGET)
	./$(TARGET)

test:
	$(CC) $(CFLAGS) -o tests/test_collision.exe tests/test_collision.c src/collision.c src/level.c src/scenery.c tests/audio_stub.c -lm
	./tests/test_collision.exe
	$(CC) $(CFLAGS) -o tests/test_weapon.exe tests/test_weapon.c src/weapon.c src/player.c src/collision.c src/level.c src/scenery.c tests/audio_stub.c -lm
	./tests/test_weapon.exe
	$(CC) $(CFLAGS) -o tests/test_ai.exe tests/test_ai.c src/enemy_ai.c src/weapon.c src/collision.c src/level.c src/scenery.c tests/audio_stub.c -lm
	./tests/test_ai.exe
	$(CC) $(CFLAGS) -o tests/test_door.exe tests/test_door.c src/door.c src/enemy_ai.c src/weapon.c src/player.c src/collision.c src/level.c src/scenery.c tests/audio_stub.c -lm
	./tests/test_door.exe
	$(CC) $(CFLAGS) -o tests/test_levels.exe tests/test_levels.c src/progress.c src/enemy_ai.c src/weapon.c src/collision.c src/level.c src/scenery.c tests/audio_stub.c -lm
	./tests/test_levels.exe
	$(CC) $(CFLAGS) -o tests/test_scenery.exe tests/test_scenery.c src/enemy_ai.c src/weapon.c src/collision.c src/level.c src/scenery.c tests/audio_stub.c -lm
	./tests/test_scenery.exe
	$(CC) $(CFLAGS) -o tests/test_models.exe tests/test_models.c src/model.c src/texture.c src/scenery.c -lm
	./tests/test_models.exe

clean:
	rm -f src/*.o third_party/miniaudio/miniaudio.o $(TARGET)

.PHONY: all run test clean
