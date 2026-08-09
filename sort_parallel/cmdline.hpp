#if !defined _CMDLINE_HPP
#define _CMDLINE_HPP

#include <cstdio>
#include <string>
#include <cstdlib>

#include "config.hpp"
#include <cctype>
#include <cstdlib>

static inline void usage(const char *argv0) {
    std::printf("--------------------\n");
    std::printf("Usage: %s -s N -r R -t T\n", argv0);
    std::printf("\nRequired:\n");
    std::printf(" -s N   array size (e.g., -s 10M, -s 100M)\n");
    std::printf(" -r R   record payload in bytes (e.g., -r 8, -r 64, -r 256)\n");
    std::printf(" -t T   number of FastFlow threads (e.g., -t 16, -t 32)\n");
    std::printf("--------------------\n");
}

// Helper function to parse size with possible 'M' suffix
static long long parseSize(const char* str) {
    char* endptr;
    long long val = strtoll(str, &endptr, 10);
    if (*endptr == 'M' || *endptr == 'm') {
        val *= 1000000; // 1 million
    } else if (*endptr != '\0') {
        return -1; // invalid format
    }
    return val;
}


inline bool isNumber(const char* str, long& num) {
    char* end;
    num = strtol(str, &end, 10);
    return *end == '\0';
}

int parseCommandLine(int argc, char *argv[]) {
    extern char *optarg;
    const std::string optstr = "s:r:t:";
    int opt;

    while ((opt = getopt(argc, argv, optstr.c_str())) != -1) {
        switch (opt) {
            case 's': {
                long long size = parseSize(optarg);
                if (size <= 0) {
                    std::fprintf(stderr, "Error: invalid size format for '-s' option\n");
                    usage(argv[0]);
                    return -1;
                }
                ARRAY_SIZE = size;
            } break;
            case 'r': {
                long record_size = 0;
                if (!isNumber(optarg, record_size)) {
                    std::fprintf(stderr, "Error: wrong '-r' option\n");
                    usage(argv[0]);
                    return -1;
                }
                if (record_size <= 0) {
                    std::fprintf(stderr, "Error: payload size must be positive\n");
                    usage(argv[0]);
                    return -1;
                }
                RPAYLOAD = record_size;
            } break;
            case 't': {
                long threads = 0;
                if (!isNumber(optarg, threads)) {
                    std::fprintf(stderr, "Error: wrong '-t' option\n");
                    usage(argv[0]);
                    return -1;
                }
                if (threads <= 0) {
                    std::fprintf(stderr, "Error: number of threads must be positive\n");
                    usage(argv[0]);
                    return -1;
                }
                if (threads > 1 && threads < 4) {
                    std::fprintf(stderr, "Error: number of threads must be 1 or greater than 3\n");
                    usage(argv[0]);
                    return -1;
                }
                NUM_THREADS = threads;
            } break;
            default:
                usage(argv[0]);
                return -1;
        }
    }

    // Validate mandatory parameters
    if (ARRAY_SIZE == 0 || RPAYLOAD == 0 || NUM_THREADS == 0) {
        std::fprintf(stderr, "Error: all parameters (-s, -r, -t) are mandatory!\n");
        usage(argv[0]);
        return -1;
    }

    return 0; 
}

#endif // _CMDLINE_HPP