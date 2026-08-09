#if !defined _UTILITY_HPP
#define _UTILITY_HPP

#include "config.hpp"
#include <ff/ff.hpp>
using namespace ff;  



struct Record {
    unsigned long key;
    char* rpayload;
};

struct Chunk {
    std::vector<Record> data;
    Chunk() = default;
    Chunk(std::vector<Record>&& d) : data(std::move(d)) {}
};

// Emitter: divides the array into chunks, sends to SortWorkers
struct Emitter : ff_node {
    Emitter(Record *A, int n, int pardegree)
        : A(A), n(n), pardegree(pardegree) {}

    void* svc(void*) {
        int chunk_size = n / pardegree;
        int rest = n % pardegree;
        int offset = 0;
        for (int i = 0; i < pardegree; ++i) {
            int size = chunk_size + (rest-- > 0 ? 1 : 0);
            std::vector<Record> v(A + offset, A + offset + size);
            offset += size;
            ff_send_out(new Chunk(std::move(v)));
        }
        return EOS;
    }
    Record *A;
    int n, pardegree;
};

// SortWorker: sorts a chunk
struct SortWorker : ff_node {
    void* svc(void* task) {
        Chunk* c = static_cast<Chunk*>(task);
        std::sort(c->data.begin(), c->data.end(), [](auto &a, auto &b){ return a.key < b.key; });
        
        return c;
    }
};


// MergeCollector: collects sorted chunks, emits pairs to MergeWorkers
struct MergeCollector : ff_node {
    MergeCollector(int total, Record* out)
        : total(total), out(out) {}

    void* svc(void* task) {
        Chunk* c = static_cast<Chunk*>(task);
        if (!c) return EOS;
        buffer.push_back(c);
        if (buffer.size() >= 2) {
            auto* p = new std::pair<Chunk*,Chunk*>(buffer[0], buffer[1]);
            buffer.erase(buffer.begin());
            buffer.erase(buffer.begin());
            ff_send_out(p);
            return GO_ON;
        }
        if (buffer.size() == 1 && (int)buffer[0]->data.size() == total) {
            std::copy(buffer[0]->data.begin(), buffer[0]->data.end(), out);
            buffer.clear();
            return EOS;
        }
        return GO_ON;
    }

    std::vector<Chunk*> buffer;
    int total;
    Record* out;
};

// MergeWorker: merges two sorted chunks
struct MergeWorker : ff_node_t<std::pair<Chunk*,Chunk*>, Chunk> {
    Chunk* svc(std::pair<Chunk*,Chunk*>* p) {
        if (!p) return EOS;
        Chunk* a = p->first;
        Chunk* b = p->second;
        auto &v1 = a->data;
        auto &v2 = b->data;
        
        Chunk* out = new Chunk;
        out->data.reserve(v1.size() + v2.size());
        std::merge(v1.begin(), v1.end(), v2.begin(), v2.end(), std::back_inserter(out->data),
                   [](const Record& x, const Record& y){ return x.key < y.key; });
        
        ff_send_out(out);
        return GO_ON;
    }
};


void mergesort_ff(Record *A, int n, int pardegree) {
    if (pardegree <= 1) {
        std::sort(A, A + n, [](auto &a, auto &b){ return a.key < b.key; });
        return;
    }

    // Sort stage farm
    int num_sortworkers = (pardegree-2)/2;
    Emitter emitter(A, n, num_sortworkers);
    std::vector<ff_node*> sw;
    for (int i = 0; i < num_sortworkers; ++i) sw.push_back(new SortWorker());
    ff_farm sort_farm(sw, &emitter, nullptr);
    sort_farm.remove_collector(); 

    ff_farm merge_farm;
    MergeCollector collector(n, A);
    merge_farm.add_emitter(&collector);

    // Merge stage farm
    int num_mergeworkers = (pardegree - 2 + 2 - 1) / 2;
    std::vector<ff_node*> mw;
    for (int i = 0; i < num_mergeworkers; ++i) mw.push_back(new MergeWorker());
    merge_farm.add_workers(mw);
    merge_farm.wrap_around(); 
    merge_farm.cleanup_workers();

    // Pipeline connecting sort and merge stages
    ff_Pipe pipe(sort_farm, merge_farm);
    if (pipe.run_and_wait_end()<0) {
        error("running pipe\n");
    }
}

# if 0
/*
 * Struct used to merge chunks in a previous version of parallel_mergesort
*/
struct MergeEmitter : ff_node {
    std::vector<Chunk*> chunks;
    MergeEmitter(std::vector<Chunk*>&& c) : chunks(std::move(c)) {}

    void * svc(void *) {
        for (auto *c : chunks) {
            ff_send_out(c);
        }
        return EOS;  
    }
};

/*
 * Function used to merge multiple chunks in a previous version of parallel_mergesort
*/
void merge(Record *A, size_t n, std::vector<Chunk> completed, int pardegree) {
    std::vector<Chunk*> ptrs;
    ptrs.reserve(completed.size());
    for (auto &c : completed) {
        ptrs.push_back(new Chunk(std::move(c.data)));
    }

    MergeEmitter emitter(std::move(ptrs));

    ff_farm farm;
    MergeCollector collector((int)n, A);
    farm.add_emitter(&collector);
    std::vector<ff_node*> mw;
    for (int i = 0; i < pardegree; ++i)
        mw.push_back(new MergeWorker());
    farm.add_workers(mw);
    farm.wrap_around(); 
    farm.cleanup_workers();

    ff_Pipe pipe(emitter, farm);
    pipe.run_and_wait_end();
}
#endif

Record *generateRandomArray(size_t n) { 
    Record *A = (Record*)malloc(sizeof(Record)*n + RPAYLOAD*n);
    for (size_t i = 0; i < n; ++i) {
        A[i].key = rand();
        A[i].rpayload = (char*)malloc(RPAYLOAD * sizeof(char));  
        if (A[i].rpayload == NULL) {
            error("error during payload allocation");
        }
    }
    return A;
}

bool isArraySorted(Record *a, size_t n) { 
    for (size_t i = 1; i < n; ++i) {
        if (a[i-1].key > a[i].key) {
            return false;
        }
    }
    return true;
}


void deallocateArray(Record *a, size_t n) {
    for (size_t i = 0; i < n; ++i) {
        free(a[i].rpayload);  
    }  
    free(a);
}

#endif  // _UTILITY_HPP