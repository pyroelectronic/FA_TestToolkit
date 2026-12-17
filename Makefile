IGH_PREFIX ?= $(CURDIR)/build/igh-1.7
IGH_REV := $(file <tools/igh17.rev)
CXXFLAGS ?= -O2 -g

SOURCES = src/main.cpp src/sdo.cpp src/profile.cpp src/service.cpp src/records.cpp src/diagnostics.cpp src/stream_test.cpp

build/fa-testtool: $(SOURCES) $(wildcard src/*.hpp) Makefile tools/igh17.rev $(IGH_PREFIX)/include/ecrt.h $(IGH_PREFIX)/lib/libethercat.so
	mkdir -p build
	$(CXX) $(CPPFLAGS) -DFA_IGH_REV='"$(IGH_REV)"' -I$(IGH_PREFIX)/include $(CXXFLAGS) -std=c++17 -Wall -Wextra -Wpedantic \
		$(SOURCES) -o $@ -pthread $(LDFLAGS) -L$(IGH_PREFIX)/lib -Wl,-rpath,$(IGH_PREFIX)/lib -lethercat
