CXX ?= g++
CXXFLAGS ?= -O2 -g
CXXFLAGS += -std=c++20 -Wall -Wextra -Wpedantic $(shell pkg-config --cflags sdl3 sdl3-ttf libopenmpt vorbisfile vorbis ogg)
LDFLAGS += $(shell pkg-config --libs sdl3 sdl3-ttf libopenmpt vorbisfile vorbis ogg)

SRC := $(wildcard src/*.cpp)
OBJ := $(SRC:.cpp=.o)

.PHONY: all clean run

all: arcade-lines

arcade-lines: $(OBJ)
	$(CXX) $(OBJ) -o $@ $(LDFLAGS)

src/%.o: src/%.cpp
	$(CXX) $(CXXFLAGS) -Isrc -c $< -o $@

run: arcade-lines
	./arcade-lines

clean:
	rm -f $(OBJ) arcade-lines
