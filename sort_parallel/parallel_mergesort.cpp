#include <mpi.h>
#include <iostream>
#include "utility.hpp"  
#include "config.hpp"    
#include "cmdline.hpp"   

constexpr int DATA_TAG   = 1;
constexpr int RESULT_TAG = 2;

// Check MPI errors
#define CHECK_ERROR(err) do {								\
	if (err != MPI_SUCCESS) {								\
		char errstr[MPI_MAX_ERROR_STRING];					\
		int errlen=0;										\
		MPI_Error_string(err,errstr,&errlen);				\
		std::cerr											\
			<< "MPI error code " << err						\
			<< " (" << std::string(errstr,errlen) << ")"	\
			<< " line: " << __LINE__ << "\n";				\
		MPI_Abort(MPI_COMM_WORLD, err);						\
		std::abort();										\
	}														\
} while(0)

/**
 * Compute a specific range [start, end) for a given 'rank'
 * out of 'P' total ranks, to process a total of 'N' items.
*/
void compute_range(size_t N, size_t P, int rank, size_t &start, size_t &end) {
    size_t chunk_size = N/P;
    size_t rem = N%P;
    start = chunk_size;
    end = start+chunk_size+rem;
    if(rank==0) return;
    for(int i=0;i<rank-1;i++) {
        start = end;
        end = start + chunk_size;
    }
    return;
}

void Master(int rank, int size, std::vector<Record> &local) {
    // Sort the local chunk
    size_t n1 = local.size();
    mergesort_ff(local.data(), n1, NUM_THREADS);

    // Receive sorted chunk from the respective Worker
    int worker = rank ^ 1;
    MPI_Status st;
    CHECK_ERROR(MPI_Probe(worker, RESULT_TAG, MPI_COMM_WORLD, &st));
    int cnt;
    CHECK_ERROR(MPI_Get_count(&st, MPI_BYTE, &cnt));
    size_t n2 = cnt / sizeof(Record);
    std::vector<Record> buf(n2);
    CHECK_ERROR(MPI_Recv(buf.data(), cnt, MPI_BYTE,
                         worker, RESULT_TAG, MPI_COMM_WORLD, MPI_STATUS_IGNORE));

    // First merge
    std::vector<Record> current(n1 + n2);
    std::merge(local.begin(), local.end(), buf.begin(), buf.end(), current.begin(),[](auto &x, auto &y){return x.key<y.key;});
        
    // Handle tree-structured merging
    for (int lvl = 1; ; ++lvl) {
        // Compute the communication distance at this level (2^lvl)
        int offset = 1 << lvl;
        if (offset >= size) break;
        // Determine if this process is a sender at the current level
        // A process sends if bit 'lvl' in its rank is set to 1
        bool send_role = ((rank >> lvl) & 1);
        if (send_role) {
            // Compute the receiver's rank: sender sends to (rank - offset)
            int tgt = rank - offset;
            CHECK_ERROR(MPI_Send(current.data(), current.size()*sizeof(Record), MPI_BYTE,
                                 tgt, RESULT_TAG, MPI_COMM_WORLD));
            // Sender has finished its role; it exits the reduction
            return;
        } else {
            // Compute the sender's rank: receiver gets from (rank + offset)
            int src = rank + offset;
            // If the sender rank is out of bounds, skip this level
            if (src >= size) continue;
            CHECK_ERROR(MPI_Probe(src, RESULT_TAG, MPI_COMM_WORLD, &st));
            CHECK_ERROR(MPI_Get_count(&st, MPI_BYTE, &cnt));
            size_t n3 = cnt / sizeof(Record);
            std::vector<Record> buf2(n3);
            CHECK_ERROR(MPI_Recv(buf2.data(), cnt, MPI_BYTE,
                                 src, RESULT_TAG, MPI_COMM_WORLD, MPI_STATUS_IGNORE));
            std::vector<Record> next(current.size() + n3);
            std::merge(current.begin(), current.end(), buf2.begin(), buf2.end(), next.begin(),[](auto &x, auto &y){return x.key<y.key;});
            // Update the current chunk with the merged result
            current = std::move(next);
        }
    }

    if (rank == 0) {
        if(current.size()!=ARRAY_SIZE) std::cerr << "Error: some elements are missing" << std::endl;
        else {
            if (!isArraySorted(current.data(), ARRAY_SIZE))
                std::cerr << "Error: array not sorted correctly" << std::endl;
        }
    }
}

void Worker(int rank,int size, std::vector<Record> &local) {
    // Sort and send to the respective master
    size_t n = local.size();
    mergesort_ff(local.data(), n, NUM_THREADS);
    int master = rank ^ 1;
    CHECK_ERROR(MPI_Send(local.data(), n*sizeof(Record), MPI_BYTE,
                         master, RESULT_TAG, MPI_COMM_WORLD));
}

int main(int argc, char *argv[]) {
    if (parseCommandLine(argc, argv) < 0) { 
        usage(argv[0]); 
        return -1; 
    }
    
    int provided;
    MPI_Init_thread(&argc, &argv, MPI_THREAD_FUNNELED, &provided);

    int rank;
    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    if (provided < MPI_THREAD_FUNNELED) {
        if (rank == 0)
            std::cerr << "Error: MPI thread support is insufficient (provided level: " << provided << ")" << std::endl;
        MPI_Abort(MPI_COMM_WORLD, -1);
    }
    int size;
    MPI_Comm_size(MPI_COMM_WORLD, &size);

    if ((size > 2) && (size % 2 != 0)) {
        if (rank == 0) std::cerr << "Just one node is required, or an even number of nodes" << std::endl;
        MPI_Abort(MPI_COMM_WORLD, -1);
    }

    Record *A = generateRandomArray(ARRAY_SIZE);
    ffTime(START_TIME);
    if (size>1) {
        // Compute the chunk for each node
        std::vector<size_t> starts(size), ends(size);
        for (int r = 0; r < size; ++r) {
            compute_range(ARRAY_SIZE, size, r, starts[r], ends[r]);
        }      
        std::vector<Record> local(A + starts[rank], A + ends[rank]);
        
        if (rank % 2 == 1)  Worker(rank, size, local);
        else                Master(rank, size, local);

        MPI_Barrier(MPI_COMM_WORLD);
    }
    else
        mergesort_ff(A, (int) ARRAY_SIZE, (int) NUM_THREADS);
    ffTime(STOP_TIME);
    if(size == 1) {
        if(!isArraySorted(A,ARRAY_SIZE))
        error("Array not sorted correctly\n");
    }
    
    if (rank == 0) {
        std::cout << "Elapsed time: " << ffTime(GET_TIME) << " ms\n";
        deallocateArray(A, ARRAY_SIZE);
    }
    MPI_Finalize();
    return 0;
}
