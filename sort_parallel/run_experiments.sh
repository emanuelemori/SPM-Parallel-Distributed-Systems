#!/bin/bash
echo "srun make"
srun make all
# Launches the program on 1, 2, 4, and 8 nodes, one after the other.
for N in 1 2 4 8; do
    for t in 1 8 16 32; do
        for s in $((2**10)) $((2**20)) $((2**27)); do
            for r in 8 64 256; do
                if [[ ! ($N -gt 1 && $t -eq 1) ]]; then #if !(N > 1 E t == 1)
                    echo "srun --nodes=$N --mpi=pmix ./parallel_mergesort -s $s -r $r -t $t"
                    srun --nodes=$N \
                        --ntasks-per-node=1 \
                        --time=00:03:00 \
                        --mpi=pmix  \
                        ./parallel_mergesort -s $s -r $r -t $t
                fi
            done
        done
    done            
done
echo "Done"