IGH_PREFIX ?= $(CURDIR)/build/igh
CXXFLAGS ?= -O2 -g

SOURCES = src/main.cpp src/sdo.cpp src/profile.cpp src/service.cpp src/records.cpp src/diagnostics.cpp src/stream_test.cpp

build/fa-testtool: $(SOURCES) $(wildcard src/*.hpp) $(IGH_PREFIX)/include/ecrt.h $(IGH_PREFIX)/lib/libethercat.so
	mkdir -p build
	$(CXX) $(CPPFLAGS) -I$(IGH_PREFIX)/include $(CXXFLAGS) -std=c++17 -Wall -Wextra -Wpedantic \
		$(SOURCES) -o $@ -pthread $(LDFLAGS) -L$(IGH_PREFIX)/lib -Wl,-rpath,$(IGH_PREFIX)/lib -lethercat
