CXX = g++
CXXFLAGS ?= -O2 -std=c++11

TARGET := MP_Project
SOURCES := main.cpp ftl.cpp address_translation.cpp garbage_collection.cpp \
           initialization.cpp nand_command.cpp
HEADERS := $(wildcard *.h)

.PHONY: all run check clean

all: $(TARGET)

$(TARGET): $(SOURCES) $(HEADERS) Makefile
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(SOURCES) $(LDFLAGS) $(LDLIBS) -o $@

run: $(TARGET)
	./$(TARGET)

check: run
	diff --strip-trailing-cr read_data.txt result.txt
	@echo "PASS: result.txt matches read_data.txt"

clean:
	$(RM) $(TARGET)
