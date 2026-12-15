CXX ?= g++
CXXFLAGS ?= -O2 -g
CXXFLAGS += -std=c++20 -Wall -Wextra -Wpedantic -MMD -MP $(shell pkg-config --cflags sdl3 sdl3-ttf libopenmpt vorbisfile vorbis ogg)
LDFLAGS += $(shell pkg-config --libs sdl3 sdl3-ttf libopenmpt vorbisfile vorbis ogg)

SRC := $(wildcard src/*.cpp)
OBJ := $(SRC:.cpp=.o)
DEPS := $(OBJ:.o=.d)

.PHONY: all clean run test

all: arcade-lines

arcade-lines: $(OBJ)
	$(CXX) $(OBJ) -o $@ $(LDFLAGS)

src/%.o: src/%.cpp
	$(CXX) $(CXXFLAGS) -Isrc -c $< -o $@

run: arcade-lines
	./arcade-lines

test: arcade-lines
	SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy ./arcade-lines --rules-test
	SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy ./arcade-lines --selftest

clean:
	rm -f $(OBJ) $(DEPS) arcade-lines

-include $(DEPS)
