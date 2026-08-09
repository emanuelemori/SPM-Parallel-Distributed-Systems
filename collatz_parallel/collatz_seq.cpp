#include <iostream>   
#include "collatz.hpp"
#include "hpc_helpers.hpp"


int main(int argc, char* argv[]) {
    if (argc < 2) {
        std::printf("Usage: %s range1 [range2 ... rangeN]\n", argv[0]);
        std::printf("Example: %s 1-100 500-1000\n", argv[0]);
        return 1;
    }
    
    // Parse input ranges
    auto ranges = parse_ranges(argc, argv);
    if (ranges.empty()) {
        std::cerr << "No valid ranges provided.\n";
        return 1;
    }
    
    
    // Process all ranges sequentially
    TIMERSTART(collatz_seq);
    for (const auto& range : ranges) {
        ull max_steps = 0;
        for (ull i = range.start; i <= range.end; ++i) {
            ull steps = collatz_steps(i);
            if (steps > max_steps) 
                max_steps = steps;
        }
        std::cout << range.start << "-" << range.end << ": " << max_steps << "\n";
    }
    TIMERSTOP(collatz_seq);
    
    return 0;
}