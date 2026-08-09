#!/bin/bash

OUTPUT_FILE="results.txt"
TEST_DIR="test_data"

# function to clean up test directories
cleanup() {
    if [ -d "$TEST_DIR" ]; then rm -rf "$TEST_DIR"; fi
}

print_header() {
    echo "=============================================="
    echo " $1"
    echo "=============================================="
}

# function to add the .original suffix to every non compressed file in order to check 
# the correctness of compression and decompression steps
change_names() {
    local dir="$1"
    
    if [ ! -d "$dir" ]; then
        echo "Error: directory '$dir' does not exist"
        return 1
    fi

    find "$dir" -type f | while read -r file; do
        if [[ "$file" != *.original && 
              "$file" != *.zz && 
              "$file" != *.zz.* && 
              "$file" != *.zip && 
              "$file" != *.zip.* ]]; then
            mv "$file" "${file}.original"
        fi
    done
}

# function to check if the decompressed files are equal to the original files
check_equals() {
    local dir="$1"
    local has_errors=0

    if [ ! -d "$dir" ]; then
        echo "Error: The directory '$dir' does not exist" 
        return 1
    fi

    find "$dir" -type f -name "*.dat" | while read -r file; do
        local original_file="${file}.original"
        
        if [ ! -f "$original_file" ]; then
            echo "ERROR: Missing file for '$file' (expected: '$original_file')"
            has_errors=1
            continue
        fi

        if ! cmp "$file" "$original_file"; then
            echo "ERROR: Differences found between '$file' and '$original_file'" 
            has_errors=1
        fi
    done

    return $has_errors
}

# function to create a directory with both small, medium and large files
create_original_test_files() {
    mkdir -p "$TEST_DIR/subdir1" "$TEST_DIR/subdir2"

    # small files (total ~3.6MB)
    dd if=/dev/urandom of="$TEST_DIR/small1.dat" bs=100K count=1 status=none
    dd if=/dev/urandom of="$TEST_DIR/small2.dat" bs=200K count=1 status=none
    dd if=/dev/urandom of="$TEST_DIR/subdir1/small4.dat" bs=10K count=1 status=none
    dd if=/dev/urandom of="$TEST_DIR/subdir1/small5.dat" bs=10K count=1 status=none
    dd if=/dev/urandom of="$TEST_DIR/subdir1/small6.dat" bs=15K count=1 status=none
    dd if=/dev/urandom of="$TEST_DIR/subdir1/small7.dat" bs=5K count=1 status=none
    dd if=/dev/urandom of="$TEST_DIR/subdir1/small8.dat" bs=1M count=1 status=none
    dd if=/dev/urandom of="$TEST_DIR/subdir2/small3.dat" bs=300K count=1 status=none

    # medium files (total ~225MB)
    dd if=/dev/urandom of="$TEST_DIR/medium2.dat" bs=32M count=1 status=none
    dd if=/dev/urandom of="$TEST_DIR/subdir1/medium3.dat" bs=64M count=1 status=none
    dd if=/dev/urandom of="$TEST_DIR/subdir2/medium1.dat" bs=16M count=1 status=none

    # big files
    dd if=/dev/urandom of="$TEST_DIR/big1.dat" bs=256M count=1 status=none
    dd if=/dev/urandom of="$TEST_DIR/subdir2/big2.dat" bs=128M count=1 status=none
}

# function to create a directory of 512 MB with files of sizes 50 KB each 
create_50kb_files() {
    mkdir -p "$TEST_DIR"
    local num_files=$((512*1024/50))  # 512MB / 50KB
    for i in $(seq 1 $num_files); do
        dd if=/dev/urandom of="$TEST_DIR/file_$i.dat" bs=50K count=1 status=none
    done
}

# function to create a directory with a single 512 MB file
create_512mb_file() {
    mkdir -p "$TEST_DIR"
    dd if=/dev/urandom of="$TEST_DIR/large_file.dat" bs=512M count=1 status=none
}



# Main execution
{
    # Clean up previous results
    > "$OUTPUT_FILE"
    cleanup
    
    #echo "Questa versione usa minizseq2 e minizpar senza getAllFiles"

    print_header "Starting Comprehensive Compression & Decompression Test Suite"
    echo "Results will be saved to $OUTPUT_FILE"
    
    # Build the executables
    echo "Building executables..."
    make all
    
    # Check if the compilation step succeeded
    if [[ ! -f minizseq || ! -f minizpar ]]; then
        echo "Error: Executables not found. Please check the compilation step."
        exit 1
    fi

    test_seq=true

    for i in {1..5}; do
        # Scenario 1: Test with original mixed files
        print_header "Scenario 1: Testing with original mixed files (small, medium, large)"
        create_original_test_files
        ./minizseq -r 1 -C 0 -q 1 "$TEST_DIR"
        ./minizseq -r 1 -D 0 -q 1 "$TEST_DIR"
        cleanup
        echo ""

        create_original_test_files
        ./minizpar -r 1 -C 0 -q 1 "$TEST_DIR"
        change_names $TEST_DIR
        ./minizpar -r 1 -D 0 -q 1 "$TEST_DIR"
        if ! check_equals "$TEST_DIR"; then        
            echo "Error during compression or decompression"
        fi
        cleanup

        # Scenario 2: Test with many 50KB files totaling 512MB
        print_header "Scenario 2: Testing with many 50KB files totaling 512MB"
        create_50kb_files
        ./minizseq -r 1 -C 0 -q 1 "$TEST_DIR"
        ./minizseq -r 1 -D 0 -q 1 "$TEST_DIR"
        cleanup
        echo ""
    
        create_50kb_files
        ./minizpar -r 1 -C 0 -q 1 "$TEST_DIR"
        change_names $TEST_DIR
        ./minizpar -r 1 -D 0 -q 1 "$TEST_DIR"
        if ! check_equals "$TEST_DIR"; then
            echo "Error during compression or decompression"   
        fi
        cleanup
        
        # Scenario 3: Test with a single 512MB file
        print_header "Scenario 3: Testing with a single 512MB file"
        create_512mb_file
        ./minizseq -r 1 -C 0 -q 1 "$TEST_DIR"
        ./minizseq -r 1 -D 0 -q 0 "$TEST_DIR"
        cleanup
        echo ""

        create_512mb_file
        ./minizpar -r 1 -C 0 -q 1 "$TEST_DIR"
        change_names $TEST_DIR
        ./minizpar -r 1 -D 0 -q 1 "$TEST_DIR"
        if ! check_equals "$TEST_DIR"; then
            echo "Error during compression or decompression"
        fi
        cleanup
    done
    
    print_header "Benchmark Test Suite Complete!"
    
} >> "$OUTPUT_FILE" 2>&1

# Display final message to console
print_header "Benchmark Test Suite Complete!"
echo "All output has been saved to $OUTPUT_FILE"