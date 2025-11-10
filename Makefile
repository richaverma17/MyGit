CXX = g++
CXXFLAGS = -std=c++17 -Wall

LIBS = -lssl -lcrypto -lz

SRC = main.cpp

TARGET = mygit

all: $(TARGET)

$(TARGET): $(SRC)
	$(CXX) $(CXXFLAGS) -o $(TARGET) $(SRC) $(LIBS)

clean:
	rm -f $(TARGET)
