# Odd Almost Perfect Numbers Solver: Examples & Benchmarks

This document provides examples of running both the OpenMP CPU solver and the hybrid WebGPU solver, along with their expected outputs and performance comparisons.

---

## 1. Hybrid CPU-GPU Solver Examples (`run_gpu.sh`)

### Run 1: Verification up to $k = 10^{13}$ ($n < 10^{26}$)
Running the solver with a limit of 10 trillion:
```bash
./run_gpu.sh 10000000000000
```

**Expected Output:**
```text
Compiling WGPU APN searcher with optimizations...
GPU compute: commencing hybrid CPU-GPU verification for odd almost perfect numbers...
Generated 102522 candidates of size k4 on CPU.
Loaded 100000 primes from CPU sieve.
  Dispatching chunk offset 0 (size 10000, threads 1000000000)...
  Dispatching chunk offset 10000 (size 10000, threads 1000000000)...
  ...
  Dispatching chunk offset 100000 (size 2522, threads 252200000)...
Verified: No odd almost perfect numbers found under limit.
```
*Total Execution Time:* **~8 seconds** (including compilation).

---

### Run 2: Verification up to $k = 10^{15}$ ($n < 10^{30}$)
Running the solver with a limit of 1 quadrillion:
```bash
./run_gpu.sh 1000000000000000
```

**Expected Output:**
```text
Compiling WGPU APN searcher with optimizations...
GPU compute: commencing hybrid CPU-GPU verification for odd almost perfect numbers...
Generated 1028473 candidates of size k4 on CPU.
Loaded 100000 primes from CPU sieve.
  Dispatching chunk offset 0 (size 10000, threads 1000000000)...
  Dispatching chunk offset 10000 (size 10000, threads 1000000000)...
  ...
  Dispatching chunk offset 1020000 (size 8473, threads 847300000)...
Verified: No odd almost perfect numbers found under limit.
```
*Total Execution Time:* **~112 seconds** (under 2 minutes).

---

## 2. Parallel CPU Solver Examples (`almost_perfect_search`)

### Run 1: Verification up to $k = 10^{11}$ ($n < 10^{22}$)
Compile:
```bash
gcc -O3 -fopenmp almost_perfect_search.c -o almost_perfect_search -lm
```

Run:
```bash
./almost_perfect_search 100000000000
```

**Expected Output:**
```text
Starting parallel search up to limit k = 100000000000 (n < 1.000000e+22)
Using 16 OpenMP threads.
Completed search. Checked 831183995 candidates in 95.29 seconds.
Rate: 8.72 million checks/sec.
No odd almost perfect numbers found.
```
*Total Execution Time:* **95.29 seconds**.

---

## 3. Performance Summary & Scaling

| Engine           | Search Boundary ($k$) | Threads/Candidates    | Time (sec) | Effective Rate (checks/sec) | Speedup vs CPU         |
|:-----------------|:----------------------|:----------------------|:-----------|:----------------------------|:-----------------------|
| **CPU (OpenMP)** | $10^{11}$             | $8.31 \times 10^8$    | $95.3$     | $8.72 \times 10^6$          | $1.0\times$ (Baseline) |
| **GPU (WebGPU)** | $10^{13}$             | $1.02 \times 10^{10}$ | $9.3$      | $1.10 \times 10^9$          | **$126\times$**        |
| **GPU (WebGPU)** | $10^{15}$             | $1.02 \times 10^{11}$ | $112.0$    | $9.18 \times 10^8$          | **$105\times$**        |
