#include <iostream>
#include <vector>
#include <thread>
#include <atomic>
#include <algorithm>
#include <utility>
#include "collatz.hpp"
#include "hpc_helpers.hpp"
#include <future>

using ull = unsigned long long;

void static_schedule(const Options& opts, std::vector<Result>& results) {
    // Iterate for every given range
    for (size_t range_idx = 0; range_idx < opts.ranges.size(); ++range_idx) {
        // Compute the size of the current range
        const auto& range = opts.ranges[range_idx];
        const ull range_size = range.end - range.start + 1;
        // Compute the total number of chunks needed to cover this range
        const ull total_chunks = (range_size + opts.chunk_size - 1) / opts.chunk_size;

        std::vector<std::thread> threads;
        
        // Initialize vectors to store each thread's local maximum results        
        std::vector<ull> local_max_steps(opts.threads, 0);
        std::vector<ull> local_max_nums(opts.threads, range.start);

        // Worker function that each thread will execute
        auto worker = [&](size_t thread_id) {
            ull current_max = 0;
            ull current_num = range.start;
            // Block-cyclic distribution of chunks to threads
            for (ull chunk_id = thread_id; chunk_id < total_chunks; chunk_id += opts.threads) {
                // Compute start and end of the current chunk
                const ull start = range.start + chunk_id * opts.chunk_size;
                const ull end = std::min(start + opts.chunk_size - 1, range.end);
                // Process each number in the chunk
                for (ull i = start; i <= end; ++i) {
                    const ull steps = collatz_steps(i);
                    // Update local max if current number has more steps
                    if (steps > current_max) {
                        current_max = steps;
                        current_num = i;
                    }
                }
            }
            // Store thread's results in shared vectors            
            local_max_steps[thread_id] = current_max;
            local_max_nums[thread_id] = current_num;
        };      
        // Create and launch all threads
        for (size_t t = 0; t < opts.threads; ++t) {
            threads.emplace_back(worker, t);
        }
        // Wait for all threads to complete
        for (auto& t : threads) t.join();

        ull global_max_steps = 0;
        ull global_max_num = range.start;
        // Find global max steps with its corresponding number
        for (size_t i = 0; i < local_max_steps.size(); ++i) {
            if (local_max_steps[i] > global_max_steps) {
                global_max_steps = local_max_steps[i];
                global_max_num = local_max_nums[i];
            }
        }
        // Store the final result for this range
        results[range_idx] = {global_max_num, global_max_steps, range_idx};
    }
}

void dynamic_schedule(const Options& opts, std::vector<Result>& results) {
    // Iterate for every given range
    for (size_t range_idx = 0; range_idx < opts.ranges.size(); ++range_idx) {
        const auto& range = opts.ranges[range_idx];
        // Atomic counter for dynamic work distribution
        std::atomic<ull> current_pos(range.start);
        // Thread-local result structure with cache alignment
        struct alignas(16) ThreadResult {
            ull max_steps = 0;
            ull max_num = 0;
        };
        // Worker task function for dynamic scheduling
        auto worker_task = [&]() -> ThreadResult {
            ThreadResult local{};
            local.max_num = range.start;
            // Dynamic work fetching loop
            while (true) {
                // Atomically fetch next chunk starting position
                const ull chunk_start = current_pos.fetch_add(opts.chunk_size, std::memory_order_relaxed);
                // Exit if we've processed the entire range
                if (chunk_start > range.end) 
                    break;
                // Compute chunk end, handling the last chunk
                const ull chunk_end = std::min(chunk_start + opts.chunk_size - 1, range.end);
                // Process each number in the current chunk
                for (ull i = chunk_start; i <= chunk_end; ++i) {
                    const ull steps = collatz_steps(i);
                    // Update local max if current number has more steps
                    if (steps > local.max_steps) {
                        local.max_steps = steps;
                        local.max_num = i;
                    }
                }
            }
            return local;
        };
        // Vector to hold futures for asynchronous tasks
        std::vector<std::future<ThreadResult>> futures;
        futures.reserve(opts.threads); 
        // Launch all worker tasks
        for (unsigned t = 0; t < opts.threads; ++t) {
            futures.emplace_back(std::async(std::launch::async, worker_task));
        }
        // Reduce results
        ull global_max_steps = 0;
        ull global_max_num = range.start;
        for (auto& future : futures) {
            ThreadResult res = future.get();
            if (res.max_steps > global_max_steps) {
                global_max_steps = res.max_steps;
                global_max_num = res.max_num;
            }
        }
        // Store the final result for this range
        results[range_idx] = {global_max_num, global_max_steps, range_idx};
    }
}

int main(int argc, char* argv[]) {
    Options opts = parse_options(argc, argv);
    
    if (opts.ranges.empty()) {
        std::cerr << "Usage: " << argv[0] << " [-d] [-n threads] [-c chunk_size] ranges...\n";
        std::cerr << "Example: " << argv[0] << " 1-1000 50000000-100000000 1000000000-1100000000\n";
        return 1;
    }

    std::vector<Result> results(opts.ranges.size());

    // Sort the ranges in the options using a custom comparator
    std::sort(opts.ranges.begin(), opts.ranges.end(), 
        // Lambda function defining the custom sorting criteria
        [](const Range &a, const Range &b) {
            // Create tuples for comparison to establish a strict weak ordering
            // Primary sort key: range size (end - start)
            // Secondary sort key: end value of the range
            return std::make_tuple(a.end - a.start, a.end) < std::make_tuple(b.end - b.start, b.end);
        }
    );

    
    if (opts.dynamic) {
        TIMERSTART(collatz_par_dynamic);
        dynamic_schedule(opts,results);
        TIMERSTOP(collatz_par_dynamic);
    } else {
        TIMERSTART(collatz_par_static);
        static_schedule(opts, results);
        TIMERSTOP(collatz_par_static);
    }

    // Print the results, please set print_results to false if you want to check only the duration of the two implementations
    bool print_results = true;
    if(print_results) {
        for (const auto& res : results) {
            std::cout << opts.ranges[res.range_index].start << "-" << opts.ranges[res.range_index].end << ": " << res.steps << "\n";
        }
    }

    return 0;
}