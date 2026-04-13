# ======== Makefile =========
CC     = gcc
CFLAGS = -Wall -Wextra -g
LIBS   = -lSDL2 -lSDL2_image -lSDL2_mixer -lSDL2_ttf

# Ajouter enigme.c ici (conformément au Readme)
SRC = source/main.c source/helper.c enigme.c

OBJ = $(SRC:.c=.o)
TARGET = game

all: $(TARGET)

$(TARGET): $(OBJ)
	$(CC) $(CFLAGS) -o $@ $^ $(LIBS)

%.o: %.c
	$(CC) $(CFLAGS) -c -o $@ $<

clean:
	rm -f $(OBJ) $(TARGET)

.PHONY: all clean
