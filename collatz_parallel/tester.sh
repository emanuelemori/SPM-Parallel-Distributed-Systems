#!/bin/bash
OUTPUT_FILE="results.txt"

# Clean up previous results
> "$OUTPUT_FILE"

{
echo "=============================================="
echo " Starting Comprehensive Collatz Benchmark Test Suite"
echo " Results will be saved to $OUTPUT_FILE"
echo "=============================================="

# Clean and rebuild
echo "Running make clean..."
make clean
echo "Running make all..."
make all

# Check if the compilation step succeeded
if [[ ! -f collatz_par || ! -f collatz_seq ]]; then
    echo "Error: Executables not found. Please check the compilation step."
    exit 1
fi

# Input ranges (grouped ranges for testing)
RANGES=(
    "1-1000 1001-1000000"
    "100000001-400000000 400000001-1000000000"
)

# Function to print section header
print_section() {
    echo ""
    echo "--------------------------------------------------"
    echo "$1"
    echo "--------------------------------------------------"
}

# Sequential baseline
print_section "SEQUENTIAL EXECUTION TESTS"
for range in "${RANGES[@]}"; do
    print_section "Testing ranges: $range"
    for i in {1..3}; do
        echo "Run #$i: ./collatz_seq $range"
        ./collatz_seq $range
        echo ""
    done
done

# Testing parallel configurations
for range in "${RANGES[@]}"; do
    print_section "TESTING RANGES: $range"
    for threads in 16 32; do 
        for chunk in 1 64; do 
            echo "THREAD COUNT: $threads, CHUNK SIZE: $chunk, RANGES: $range"
            # Static scheduling
            echo ""
            echo "SCHEDULING: static"
            for i in {1..3}; do
                echo "Run #$i: ./collatz_par -n $threads -c $chunk $range"
                ./collatz_par -n $threads -c $chunk $range
                echo ""
            done
            # Dynamic scheduling
            echo ""
            echo "SCHEDULING: dynamic"
            for i in {1..3}; do
                echo "Run #$i: ./collatz_par -d -n $threads -c $chunk $range"
                ./collatz_par -d -n $threads -c $chunk $range
                echo ""
            done            
        done
    done
done


echo ""
echo "=============================================="
echo " Benchmark Test Suite Complete!"
echo " All results have been saved to $OUTPUT_FILE"
echo "=============================================="
} >> "$OUTPUT_FILE" 2>&1

echo "=============================================="
echo " Benchmark Test Suite Complete!"
echo " All output has been saved to $OUTPUT_FILE"
echo "=============================================="