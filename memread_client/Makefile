CXX = g++

CXXFLAGS = -std=c++23 -O3 -I./include/
LDFLAGS = -L./libs/
LDLIBS = -limtui -limtui-ncurses -lncurses

TARGET = build/memread


all:
	mkdir -p build
	$(CXX) memread.cpp $(wildcard ./src/*.cpp) $(CXXFLAGS) $(LDFLAGS) $(LDLIBS) -o $(TARGET)

clean:
	rm -rf build
