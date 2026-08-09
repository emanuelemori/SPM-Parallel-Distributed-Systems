#include <iostream>   
#include <vector>     
#include <sstream>  
#include <getopt.h>

using ull = unsigned long long;

ull collatz_steps(ull n) {
    ull steps = 0;
    while(n != 1) {
        n = (n%2==0) ? n / 2 : 3 * n + 1;
        ++steps;
    }
    return steps;
}

struct Range {
    ull start;
    ull end;
};

struct Result {
    ull number;
    ull steps;
    size_t range_index;
};

std::vector<Range> parse_ranges(int argc, char* argv[]) {
    std::vector<Range> ranges;
    
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        size_t dash_pos = arg.find('-');
        
        if (dash_pos == std::string::npos) {
            std::cerr << "Invalid range format: " << arg << ". Use n1-n2.\n";
            continue;
        }
        
        ull start, end;
        std::istringstream iss_start(arg.substr(0, dash_pos));
        std::istringstream iss_end(arg.substr(dash_pos + 1));
        
        if (!(iss_start >> start) || !(iss_end >> end)) {
            std::cerr << "Invalid numbers in range: " << arg << "\n";
            continue;
        }
        
        if (start > end) {
            std::cerr << "Start is greater than end in range: " << arg << "\n";
            continue;
        }
        
        ranges.push_back({start, end});
    }
    
    return ranges;
}

struct Options {
    bool dynamic = false;
    unsigned threads = 16;
    ull chunk_size = 1;
    std::vector<Range> ranges;
};

Options parse_options(int argc, char* argv[]) {
    Options opts;
    int opt;
    
    while ((opt = getopt(argc, argv, "dn:c:")) != -1) {
        switch (opt) {
            case 'd': opts.dynamic = true; break;
            case 'n': opts.threads = std::stoul(optarg); break;
            case 'c': opts.chunk_size = std::stoull(optarg); break;
            default: break;
        }
    }

    for (int i = optind; i < argc; ++i) {
        std::string arg = argv[i];
        size_t dash_pos = arg.find('-');
        
        if (dash_pos == std::string::npos) {
            std::cerr << "Invalid range format: " << arg << "\n";
            continue;
        }
        
        ull start, end;
        std::istringstream iss_start(arg.substr(0, dash_pos));
        std::istringstream iss_end(arg.substr(dash_pos + 1));
        
        if (!(iss_start >> start) || !(iss_end >> end)) {
            std::cerr << "Invalid numbers in range: " << arg << "\n";
            continue;
        }
        
        if (start > end) {
            std::cerr << "Start > end in range: " << arg << "\n";
            continue;
        }
        
        opts.ranges.emplace_back(Range{start, end});
    }

    return opts;
}