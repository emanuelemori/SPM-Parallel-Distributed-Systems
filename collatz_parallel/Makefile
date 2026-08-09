CXX         = g++ -std=c++23
OPTFLAGS    = -O3 -march=native -flto -funroll-loops
CXXFLAGS   += -Wall
INCLUDES    = -I./include   
LIBS        = -pthread

SEQ_TARGET  = collatz_seq
PAR_TARGET  = collatz_par
TARGETS     = $(SEQ_TARGET) $(PAR_TARGET)

all: $(TARGETS)

$(SEQ_TARGET): % : %.cpp collatz.cpp
	$(CXX) $(INCLUDES) $(CXXFLAGS) $(OPTFLAGS) -o $@ $^

$(PAR_TARGET): % : %.cpp collatz.cpp
	$(CXX) $(INCLUDES) $(CXXFLAGS) $(OPTFLAGS) -o $@ $^ $(LIBS)

clean:
	rm -f $(TARGETS)

cleanall: clean
	rm -f *.o




