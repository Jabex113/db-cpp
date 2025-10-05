CXX = g++
CXXFLAGS = -std=c++17 -Wall -Wextra -O2
TARGET = databos
SOURCES = main.cpp database.cpp parser.cpp executor.cpp
OBJECTS = $(SOURCES:.cpp=.o)

all: $(TARGET)

$(TARGET): $(OBJECTS)
	$(CXX) $(CXXFLAGS) -o $(TARGET) $(OBJECTS)

%.o: %.cpp
	$(CXX) $(CXXFLAGS) -c $< -o $@

clean:
	rm -f $(OBJECTS) $(TARGET)
	rm -rf databos_storage

run: $(TARGET)
	./$(TARGET)

.PHONY: all clean run
