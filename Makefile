CXX = g++
CXXFLAGS = -Wall -Wextra -std=c++17 -g
LDFLAGS = -lreadline
TARGET = filesystem
SOURCES = main.cpp cli.cpp filesystem.cpp inode.cpp block.cpp
OBJECTS = $(SOURCES:.cpp=.o)
HEADERS = cli.h filesystem.h inode.h block.h

.PHONY: all clean

all: $(TARGET)

$(TARGET): $(OBJECTS)
	$(CXX) $(OBJECTS) -o $(TARGET) $(LDFLAGS)

%.o: %.cpp $(HEADERS)
	$(CXX) $(CXXFLAGS) -c $< -o $@

clean:
	rm -f $(OBJECTS) $(TARGET) filesystem.dat

install: $(TARGET)
	cp $(TARGET) /usr/local/bin/
