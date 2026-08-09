# SPM — Parallel and Distributed Systems: Paradigms and Models

Projects developed for the course **Parallel and Distributed Systems: Paradigms and Models** (SPM), 9 CFU, MSc in Computer Science, University of Pisa — Prof. Massimo Torquati.

**Grade: 30/30**
**Exam date:** June 30, 2025

## Description

This repository collects four assignments developed throughout the course, each exploring a different parallel programming model and evaluated against a sequential (or standard library) baseline through empirical benchmarking and, where applicable, a Work-Span theoretical analysis.

## Projects

| Project | Description |
|---|---|
| [`softmax`](./softmax) | Softmax function compared across three implementations: a scalar baseline, hand-written AVX intrinsics, and compiler auto-vectorization (`#pragma GCC ivdep` with `-march=native -ffast-math -ftree-vectorize`). |
| [`collatz_parallel`](./collatz_parallel) | Parallel search for the number producing the longest Collatz sequence over given integer ranges, implemented with `std::thread`/`std::async`. Compares a static block-cyclic scheduling strategy against dynamic scheduling driven by an atomic work counter, with a Work-Span analysis of both. |
| [`miniz_parallel`](./miniz_parallel) | Parallel file compressor/decompressor built on the [miniz](https://github.com/richgel999/miniz) library and OpenMP. Parallelizes across files via OpenMP tasks and, for large files, across blocks via `taskloop`, compared against a sequential reference implementation. |
| [`sort_parallel`](./sort_parallel) | Parallel MergeSort implemented with [FastFlow](https://github.com/fastflow/fastflow) and extended with MPI for distributed multi-node execution, benchmarked against `std::sort`. |

Each subdirectory contains its own source code, `Makefile`, and a PDF report describing design choices and experimental results. 

## Build

Each project is self-contained and includes its own `Makefile`:

```bash
cd <project_directory>
make
```

## Author

Emanuele Mori — MSc in Computer Science, University of Pisa.