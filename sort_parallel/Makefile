FF_ROOT = ./fastflow  

CXX = mpicxx -std=c++20
OPTFLAGS = -O3 -march=native -ffast-math -DNDEBUG
CXXFLAGS = -Wall -I$(FF_ROOT)
LDFLAGS = -pthread

TARGET = parallel_mergesort

.PHONY: all clean cleanall
.SUFFIXES: .cpp

all: $(TARGET)

$(TARGET): parallel_mergesort.cpp cmdline.hpp config.hpp utility.hpp
	$(CXX) $(CXXFLAGS) $(OPTFLAGS) -o $@ $< $(LDFLAGS) 

clean:
	rm -f $(TARGET) *.o *~

cleanall: clean
	rm -f *.o *~