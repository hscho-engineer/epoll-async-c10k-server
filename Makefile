CXX = g++
CXXFLAGS = -O3 -Wall -std=c++14 -pthread
TARGET = async_server
SRCS = main.cpp

all: $(TARGET)

$(TARGET): $(SRCS)
	$(CXX) $(CXXFLAGS) -o $(TARGET) $(SRCS)

clean:
	rm -f $(TARGET)