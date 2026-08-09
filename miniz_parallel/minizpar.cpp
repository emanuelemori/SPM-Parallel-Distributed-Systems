#include "config.hpp"
#include "cmdline.hpp"
#include "utility.hpp"
#include "hpc_helpers.hpp"
#include "miniz.h"
#include <omp.h>
#include <vector>
#include <sys/stat.h>
#include <numeric>
#include <iostream>
#include <filesystem>
#include <fstream>
#include <string>
#include <cstring>
#include <iostream>
#include <cstring> 
#include <atomic>
#include <thread>



// it compresses the data pointed by 'ptr' and having size 'size'
// fname stores the file name of the file containing the data pointed by 'ptr'
// return true if okay, false in case of errors
static bool compressFile(unsigned char* ptr, size_t size, const std::string &fname) {
    
    // if the file is small, it is compressed in a single block
    if (size < BLOCK_SIZE)
        return compressData(ptr, size, fname);
    
    else {
        // Otherwise, the file is compressed in blocks
        size_t blockSizeStd = BLOCK_SIZE;
        size_t numBlocks    = (size + blockSizeStd - 1) / blockSizeStd;
        size_t lastSize     = (size % blockSizeStd) ? (size % blockSizeStd) : blockSizeStd;
        size_t boundStd  = compressBound(blockSizeStd);
        size_t boundLast = compressBound(lastSize);
        std::vector<unsigned char> buffer((numBlocks - 1) * boundStd + boundLast);
        std::vector<size_t> compSizes(numBlocks);

        bool ok = true;
        #pragma omp parallel
        {
            #pragma omp single
            {
                // create a task loop with 'grainsize(std::max(numBlocks/16, 4UL))' to reduce tasks management overhead
                #pragma omp taskloop grainsize(std::max(numBlocks/16, 4UL))
                for (size_t b = 0; b < numBlocks; ++b) {
                    size_t thisSize  = (b + 1 == numBlocks) ? lastSize : blockSizeStd;
                    size_t thisBound = (b + 1 == numBlocks) ? boundLast : boundStd;
                    uLongf csz = thisBound;
                    auto dst = buffer.data() + b * boundStd;
                    if (::compress2(dst, &csz, ptr + b * blockSizeStd, thisSize, Z_BEST_SPEED) != Z_OK) {
                        #pragma omp critical
                        {
                            ok = false;
                            if (QUITE_MODE >= 1) std::fprintf(stderr, "Decompression failed at block %zu\n", b);
                        }
                        csz = 0;
                    }
                    compSizes[b] = csz;
                }
            }
        }
        
        // if the compression of one or more blocks has failed, return false
        if(!ok) return false;

        // write all the metadata
        std::ofstream out(fname + SUFFIX, std::ios::binary);
        if (!out) return false;
        out.write(reinterpret_cast<const char*>(&size), sizeof(size));
        out.write(reinterpret_cast<const char*>(&blockSizeStd), sizeof(blockSizeStd));
        out.write(reinterpret_cast<const char*>(&numBlocks),    sizeof(numBlocks));
        out.write(reinterpret_cast<const char*>(compSizes.data()), numBlocks * sizeof(size_t));

        // write the compressed block
        for (size_t b = 0; b < numBlocks; ++b) {
            size_t offset = b * boundStd;
            out.write(reinterpret_cast<const char*>(buffer.data() + offset), compSizes[b]);
        }
    }
    // eventually remove the original file
    if (REMOVE_ORIGIN) std::filesystem::remove(fname);
    return true;
}

// it decompresses the data pointed by 'ptr' and having size 'size'
// fname stores the file name of the file containing the data pointed by 'ptr'
// return true if okay, false in case of errors
static bool decompressFile(unsigned char* ptr, size_t sz, const std::string &fname) {
    // read the size of the decompressed file
    if (sz < sizeof(size_t)) return false; //the decompressed file does not contain the size of the original file
    // read the original size
    size_t origSize;
    std::memcpy(&origSize, ptr, sizeof(size_t));

    // if the original file is small, decompress it in a single block
    if (origSize < BLOCK_SIZE) 
        return decompressData(ptr, sz, fname);
    
    // otherwise, decompress it in blocks
    const char*  p = reinterpret_cast<const char*>(ptr) + sizeof(size_t);
    size_t blockSizeStd, numBlocks;
    std::memcpy(&blockSizeStd, p, sizeof(blockSizeStd)); p += sizeof(blockSizeStd);
    std::memcpy(&numBlocks,    p, sizeof(numBlocks));    p += sizeof(numBlocks);

    std::vector<size_t> compSizes(numBlocks);
    std::memcpy(compSizes.data(), p, numBlocks * sizeof(size_t));
    p += numBlocks * sizeof(size_t);

    // compute the blocks' offsets
    std::vector<size_t> inOffsets(numBlocks);
    size_t acc = 0;
    for (size_t b = 0; b < numBlocks; ++b) {
        inOffsets[b] = acc;
        acc += compSizes[b];
    }
    const unsigned char* dataPtr =
        reinterpret_cast<const unsigned char*>(p);

    // output buffer
    std::vector<unsigned char> outBuf(origSize);
    size_t lastSize = (origSize % blockSizeStd) ? (origSize % blockSizeStd) : blockSizeStd;

    bool ok = true;

    #pragma omp parallel
    {
        #pragma omp single
        {
            // decompress all the blocks simultaneously, but with a small number of tasks to reduce tasks management overhead
            #pragma omp taskloop num_tasks(4)
            for (size_t b = 0; b < numBlocks; ++b) {
                size_t thisSize = (b + 1 == numBlocks) ? lastSize : blockSizeStd;
                uLongf dsz = thisSize;
                const Bytef* src = dataPtr + inOffsets[b];
                Bytef*       dst = outBuf.data() + b * blockSizeStd;
                if (::uncompress(dst, &dsz, src, compSizes[b]) != Z_OK) {
                    #pragma omp critical
                    {
                        if (QUITE_MODE >= 1) std::fprintf(stderr, "Decompression failed at block %zu\n", b);
                        ok = false;
                    }
                }
            }
        }
    }
    // if the decompression of one or more blocks has failed, return false
    if(!ok) return false;
    
    // write the decompressed file
    std::string outname = fname;
    outname.resize(outname.size() - std::strlen(SUFFIX));
    std::ofstream ofs(outname, std::ios::binary);
    if (!ofs) return false;
    ofs.write(reinterpret_cast<const char*>(outBuf.data()), outBuf.size());
    // eventually remove the original file
    if (REMOVE_ORIGIN) std::filesystem::remove(fname);
    return true;
}

// it compresses or decompresses the file named 'fname'
// return true if okay, false in case of errors
inline bool processFile(const char fname[]) {
    // if the file has already been compressed and compression is required, ignore. Similarly, if the file is not compressed and decompression is required, ignore.
    if (discardIt(fname, COMP)) {
        if (QUITE_MODE>=2){
            if (COMP) {
                std::fprintf(stderr, "%s has already a %s suffix -- ignored\n", fname, SUFFIX);
            } else {
                std::fprintf(stderr, "%s does not have a %s suffix -- ignored\n", fname, SUFFIX);
            }
        }
        return true;									
    }

    size_t sz = 0;
    unsigned char *ptr = nullptr;
    if (!mapFile(fname, sz, ptr)) {
        #pragma omp critical
        {
            if (QUITE_MODE >= 1) std::fprintf(stderr, "mapFile %s failed\n", fname);
        }
        return false;
    }
    
    bool ok = COMP ? compressFile(ptr, sz, fname) : decompressFile(ptr, sz, fname);
    unmapFile(ptr, sz);
    return ok;
}

int main(int argc, char* argv[]) {
    if (argc < 2) {
        usage(argv[0]);
        return -1;
    }
    long start = parseCommandLine(argc, argv);
    if (start<0) return -1;
    // retrieve a vector containing all the files
    auto files = getAllFiles({argv+start, argv+argc},RECUR);

    int nt = std::thread::hardware_concurrency();
    omp_set_num_threads(nt > 0 ? nt : 1);
    omp_set_nested(1);
    std::atomic<bool> overall_ok(true);
    TIMERSTART(minizpar);
    #pragma omp parallel
    {
        #pragma omp single
        {
            #pragma omp taskgroup
            {
                for (size_t i = 0; i < files.size(); ++i) {
                    #pragma omp task firstprivate(i) 
                    if(!processFile(files[i].c_str())) overall_ok.store(false,std::memory_order_relaxed);
                }
            }
        }
    }    
    TIMERSTOP(minizpar);
    if (!overall_ok.load()) {
        if (QUITE_MODE >= 1) {
            if (COMP) std::fprintf(stderr, "Errors in compression\n");
            else std::fprintf(stderr, "Errors in decompression\n");
        }
        return -1;
    }
    printf("Exiting with Success\n");
    return 0;
}