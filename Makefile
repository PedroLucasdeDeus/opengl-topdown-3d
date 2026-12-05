CC      ?= gcc
CFLAGS  = -std=gnu11 -Wall -Wextra -O2 -Isrc -Ithird_party/freeglut/include -DFREEGLUT_STATIC
LDLIBS  = third_party/freeglut/lib/libfreeglut_static.a -lopengl32 -lglu32 -lgdi32 -lwinmm
TARGET  = jogo.exe
SRC     = $(wildcard src/*.c)
OBJ     = $(SRC:.c=.o)

all: $(TARGET)

$(TARGET): $(OBJ)
	$(CC) -o $@ $(OBJ) $(LDLIBS)

src/%.o: src/%.c src/game.h
	$(CC) $(CFLAGS) -c $< -o $@

run: $(TARGET)
	./$(TARGET)

clean:
	rm -f src/*.o $(TARGET)

.PHONY: all run clean
