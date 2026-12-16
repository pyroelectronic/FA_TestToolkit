IGH_PREFIX ?= $(CURDIR)/build/igh
CXXFLAGS ?= -O2 -g

build/fa-testtool: src/main.cpp src/ec100.hpp $(IGH_PREFIX)/include/ecrt.h $(IGH_PREFIX)/lib/libethercat.so
	mkdir -p build
	$(CXX) $(CPPFLAGS) -I$(IGH_PREFIX)/include $(CXXFLAGS) -std=c++17 -Wall -Wextra -Wpedantic \
		$< -o $@ -pthread $(LDFLAGS) -L$(IGH_PREFIX)/lib -Wl,-rpath,$(IGH_PREFIX)/lib -lethercat
