# <summary>Cross-platform Makefile for Windows and Hackberry Pi CM5.</summary>
# <author>Christina Austin</author>
# <date>12/30/2026</date>
CC = gcc
CFLAGS = -Wall -Wextra -std=c17 -O2 -Iinc
TARGET = gps_tracker
SRCS = src/main.c src/gps.c src/map_tiles.c src/gpx.c
OBJS = $(SRCS:.c=.o)

ifeq ($(OS),Windows_NT)
    TARGET := $(TARGET).exe
    LDFLAGS = -lmingw32 -lSDL2main -lSDL2 -lSDL2_image -lSDL2_ttf -lsqlite3 -lm
else
    LDFLAGS = -lSDL2 -lSDL2_image -lSDL2_ttf -lsqlite3 -lm
endif

all: $(TARGET)
$(TARGET): $(OBJS)
$(CC) $(OBJS) -o $(TARGET) $(LDFLAGS)
src/%.o: src/%.c
$(CC) $(CFLAGS) -c $< -o $@
clean:
rm -f src/*.o $(TARGET)

