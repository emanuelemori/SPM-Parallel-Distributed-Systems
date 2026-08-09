#include <vector>     

using ull = unsigned long long;

struct Range {
    ull start;
    ull end;
};

struct Options {
    bool dynamic = false;
    unsigned threads = 16;
    ull chunk_size = 1;
    std::vector<Range> ranges;
};

struct Result {
    ull number;
    ull steps;
    size_t range_index;
};

ull collatz_steps(ull n);
std::vector<Range> parse_ranges(int argc, char* argv[]);
Options parse_options(int argc, char* argv[]);
