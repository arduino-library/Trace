#
# Regression tests for the Trace library
#
# Targets:
#   make -C test          build and run the unit tests on the host (g++, sanitizers)
#   make -C test clean    remove the build output
#
# Options:
#   make -C test FILTER=wrap     run only the tests whose name contains "wrap"
#   make -C test TRACE_DIR=<dir> test another version of Trace.cpp and Trace.h
#
# Trace.cpp is compiled unmodified against the replacements of the Arduino core and the
# EEPROM library in stub/.
#

CXX       ?= g++
CXXFLAGS  := -std=c++11 -O1 -g -Wall -Wextra -Werror -Wno-unused-private-field \
             -fsanitize=address,undefined -fno-sanitize-recover=undefined -fno-omit-frame-pointer
BUILD     := build
TRACE_DIR ?= ..
# another library version gets its own binary, which is always rebuilt
OTHER     := $(filter-out ..,$(TRACE_DIR))
BIN       := $(BUILD)/unit-tests$(if $(OTHER),-$(notdir $(abspath $(TRACE_DIR))))

.PHONY: all clean FORCE

# MallocNanoZone=0: on macOS, AddressSanitizer reserves the address range that the
# "nano" malloc zone wants, which prints a harmless "nano zone abandoned" warning
all: $(BIN)
	MallocNanoZone=0 ./$(BIN) $(FILTER)

$(BIN): $(wildcard *.cpp *.h stub/*.h) $(TRACE_DIR)/Trace.cpp $(TRACE_DIR)/Trace.h Makefile $(if $(OTHER),FORCE)
	mkdir -p $(BUILD)
	$(CXX) $(CXXFLAGS) -Istub -I$(TRACE_DIR) -o $@ $(wildcard *.cpp) $(TRACE_DIR)/Trace.cpp

clean:
	rm -rf $(BUILD)
