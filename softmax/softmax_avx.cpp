#include <iostream>
#include <vector>
#include <random>
#include <algorithm>
#include <limits>      
#include "hpc_helpers.hpp"
#include "avx_mathfun.h"


#include <immintrin.h>
#include <cmath>
#include <limits>



inline float avx_sum(const float *input,float *output, uint64_t length, const float max_scalar, bool aligned) {
    // Initialize a __m256 vector to zero
    __m256 sum_vec = _mm256_setzero_ps(); 
    // Initialize a __m256 vector to the maximum value
    __m256 max_val_vec = _mm256_set1_ps(max_scalar); 


    if(aligned) {
        for(uint64_t i = 0;i < length; i += 8) {
            __m256 in_vec = _mm256_load_ps(&input[i]); // Load 8 floats from input
            __m256 exp_vec = exp256_ps(_mm256_sub_ps(in_vec, max_val_vec)); // Compute exp(input[i] - max_val)
            _mm256_store_ps(&output[i], exp_vec); // Store the results in the output
            sum_vec = _mm256_add_ps(sum_vec, exp_vec); // Update the sum
        }
    }
    else {
        for(uint64_t i = 0;i < length; i += 8) {
            __m256 in_vec = _mm256_loadu_ps(&input[i]); // Load 8 floats from input
            __m256 exp_vec = exp256_ps(_mm256_sub_ps(in_vec, max_val_vec)); // Compute exp(input[i] - max_val)
            _mm256_storeu_ps(&output[i], exp_vec); // Store the results in the output
            sum_vec = _mm256_add_ps(sum_vec, exp_vec); // Update the sum
        }
    }
    

    // Allocate a temporary array of 8 floats, alligned to 32 byte
    alignas(32) float tmp[8];

    // Store the content of `sum_vec` in the temporary array `tmp`
    _mm256_store_ps(tmp, sum_vec);

    // Sum manually the eight elements of the temporary array `tmp`
    float sum = tmp[0] + tmp[1] + tmp[2] + tmp[3] + tmp[4] + tmp[5] + tmp[6] + tmp[7];

    // Return the total sum
    return sum;
}

inline float avx_max(const float * data, uint64_t length, bool aligned) {
    // Initializa a __m256 vector to - infinity
    __m256 maxVec = _mm256_set1_ps(-INFINITY);
    if(aligned) {
        for (uint64_t i=0; i < length; i += 8) {
            __m256 vec = _mm256_load_ps(&data[i]); // Load 8 floats from input
            maxVec = _mm256_max_ps(maxVec, vec); // Compute the maximum
        }
    }
    else {
        for (uint64_t i=0; i < length; i += 8) {
            __m256 vec = _mm256_loadu_ps(&data[i]); // Load 8 floats from input
            maxVec = _mm256_max_ps(maxVec, vec); // Compute the maximum
        }
    }

    // Allocate a temporary array of 8 floats, alligned to 32 byte
    alignas(32)   float tmp[8];

    // Store the content of `maxVec` in the temporary array `tmp`
    _mm256_store_ps(tmp, maxVec);

    // Compute manually the maximum of the the temporary array `tmp`
    float max_0 = tmp[0];
    float max_1 = tmp[1];
    float max_2 = tmp[2];
    float max_3 = tmp[3];
    max_0=std::max(max_0, tmp[4]);
    max_1=std::max(max_1, tmp[5]);
    max_2=std::max(max_2, tmp[6]);
    max_3=std::max(max_3, tmp[7]);
    max_0=std::max(max_0, max_1);
    max_2=std::max(max_2, max_3);

    // Return the maximum
    return std::max(max_0, max_2);    
}




void softmax_avx(const float *input, float *output, size_t K) {
    
    // Check if both the input and the output array are alligned to 32 bytes
    bool aligned = (reinterpret_cast<uintptr_t>(input) % 32 == 0) && 
                   (reinterpret_cast<uintptr_t>(output) % 32 == 0);
    
    // Compute the number of elements which will be processed by avx_max
    uint64_t i = 8*(K/8);

    float max_scalar = avx_max(input,i,aligned);
    // Compute manually the maximum among the remaining elements and the maximum obtained through `avx_max`
    for (; i < K; ++i) {
        max_scalar = std::max(max_scalar, input[i]);
    }

    // Set `i` to the number of elements which will be processed by avx_sum
    i = 8*(K/8);

    float sum_scalar = avx_sum(input,output,i,max_scalar,aligned);
    // Compute manually the sum of the exponentials of the remaining elements after subtracting the maximum value
    for (; i < K; ++i) {
        output[i] = std::exp(input[i] - max_scalar);
        sum_scalar += output[i];
    }

    // Compute the reciprocal of the total sum, necessary to compute the division
    __m256 sum_inv_vec = _mm256_set1_ps(1.0f / sum_scalar); 
    if(aligned) {
        for (i = 0; i + 8 <= K; i += 8) {
            __m256 out_vec = _mm256_load_ps(&output[i]); // Load 8 floats from the output array
            __m256 normalized_out_vec = _mm256_mul_ps(out_vec, sum_inv_vec); // Divide by the total sum
            _mm256_store_ps(&output[i], normalized_out_vec); // Store the normalized results in the output array
        }
    }
    else {
        for (i = 0; i + 8 <= K; i += 8) {
            __m256 out_vec = _mm256_loadu_ps(&output[i]); // Load 8 floats from the output array
            __m256 normalized_out_vec = _mm256_mul_ps(out_vec, sum_inv_vec); // // Divide by the total sum
            _mm256_storeu_ps(&output[i], normalized_out_vec); // Store the normalized results in the output array
        }
    }
    // Normalize manually the remaining elements 
    for (; i < K; ++i) {
        output[i] /= sum_scalar;
    }
}

std::vector<float> generate_random_input(size_t K, float min = -1.0f, float max = 1.0f) {
    std::vector<float> input(K);
    //std::random_device rd;
    //std::mt19937 gen(rd());
	std::mt19937 gen(5489); // fixed seed for reproducible results
    std::uniform_real_distribution<float> dis(min, max);
    for (size_t i = 0; i < K; ++i) {
        input[i] = dis(gen);
    }
    return input;
}

void printResult(std::vector<float> &v, size_t K) {
	for(size_t i=0; i<K; ++i) {
		std::fprintf(stderr, "%f\n",v[i]);
	}
}


int main(int argc, char *argv[]) {
	if (argc == 1) {
		std::printf("use: %s K [1]\n", argv[0]);
		return 0;		
	}
	size_t K=0;
	if (argc >= 2) {
		K = std::stol(argv[1]);
	}
	bool print=false;
	if (argc == 3) {
		print=true;
	}	

	std::vector<float> input=generate_random_input(K);
	std::vector<float> output(K);

	TIMERSTART(softime_avx);
	softmax_avx(input.data(), output.data(), K);
	TIMERSTOP(softime_avx);
	
	// print the results on the standard output
	if (print) {
		printResult(output, K);
	}
}

