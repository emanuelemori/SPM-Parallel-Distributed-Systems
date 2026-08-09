CXX        = g++ -std=c++23
INCLUDES   = -I. -I./miniz -I./include
CXXFLAGS   += -Wall
LDFLAGS    = -pthread -fopenmp
OPTFLAGS   = -O3 -march=native -ffast-math -DNDEBUG

SEQ_TARGET = minizseq
PAR_TARGET = minizpar
TARGETS    = $(SEQ_TARGET) $(PAR_TARGET)

.PHONY: all clean cleanall
.SUFFIXES: .cpp

all: $(TARGETS)

$(SEQ_TARGET): minizseq.cpp cmdline.hpp utility.hpp
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(OPTFLAGS) -o $@ $< ./miniz/miniz.c

$(PAR_TARGET): minizpar.cpp cmdline.hpp utility.hpp
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(OPTFLAGS) -o $@ $< ./miniz/miniz.c $(LDFLAGS)

clean:
	rm -f $(TARGETS) *.o *~

cleanall	: clean
	\rm -f *.o *~