
CXX = g++

CXXFLAGS  = -std=c++20
CXXFLAGS += -Wall -Werror -Wextra
CXXFLAGS += -I./include

LDFLAGS	 = -lpthread

TARGET = main

$(TARGET): main.cpp
	$(CXX) -o $@ $^ $(CXXFLAGS) $(LDFLAGS)


.PHONY: clean

clean:
	rm $(TARGET)


