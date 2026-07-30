# Odd Almost Perfect Numbers GPU Searcher

A high-performance hybrid CPU-GPU solver for **Odd Almost Perfect Numbers** ($\sigma(n) = 2n - 1$) up to $n < 4 \times 10^{36}$, utilizing a custom backtracking CPU sieve combined with a dynamic 128-bit / 256-bit WGSL compute engine.

---

## Architecture Overview

An odd almost perfect number $n$ must be a perfect square: $n = k^2$, with $k$ having at least 6 distinct prime factors. This solver splits the search into two phases:

1. **CPU Backtracking (`apn_solver.h`)**:
   - Generates candidates $k_4 = p_1^{a_1} p_2^{a_2} p_3^{a_3} p_4^{a_4}$ with 4 prime factors.
   - Packs candidates into memory and feeds them to the GPU.
   - Performs final high-precision primality verification (Miller-Rabin) on any matches reported by the GPU.

2. **GPU WGSL Compute Engine (`gpu_search.carp` / `apn_solver.h`)**:
   - Loops over $p_5$ from the prime table loaded in VRAM.
   - Calculates the final required prime factor $p_6$ in **$O(1)$** using a quadratic equation solver:
     $$p_6 \in \{ \lfloor q \rfloor, \lfloor q \rfloor + 1 \} \quad \text{where } q = \frac{\sigma(k_5^2)}{2k_5^2 - \sigma(k_5^2)}$$
   - Dynamically compiles a **128-bit engine** (modulo $2^{128}$ using 32-bit registers for limits under $10^{18}$) or a **256-bit engine** (modulo $2^{256}$ using native 64-bit `u64` limbs for limits up to $10^{18}+$) at runtime to ensure maximum GPU compute occupancy.
   - Emulates multi-limb modular arithmetic without performance penalties.
   - Dispatches threads using a 2D workgroup mapping to bypass WebGPU's 65,535 workgroup limit, chunking the candidate space to prevent GPU hangs (TDR resets).

---

## File Structure

- `gpu_search.carp`: The main Carp/Lisp orchestrator containing the 128-bit WGSL compute shader.
- `apn_solver.h`: C host backtracking, candidate packing, and Miller-Rabin checking routines.
- `run_gpu.sh`: Wrapper script that compiles and executes the GPU solver.
- `almost_perfect_search.c`: A native OpenMP C parallel CPU-only searcher (for reference/benchmarking).
- `examples.md`: Examples of running the solvers and analyzing output.
- `LICENSE`: Project license.

---

## Prerequisites

- **Carp (WGPU Branch)**: Requires a working build of the personal fork of Carp containing the WGPU backend.
- **WebGPU Native Drivers**: Vulkan, Metal, or DX12 support on your GPU.
- **C Compiler**: GCC or Clang (supporting `__int128` and OpenMP).

---

## How to Run

### Running the GPU Solver (WebGPU)

Compile and execute the hybrid GPU searcher up to a given limit $k$ ($n < k^2$):
```bash
chmod +x run_gpu.sh
./run_gpu.sh <search_limit>
```

For example, to search up to $k = 10^{13}$ ($n < 10^{26}$):
```bash
./run_gpu.sh 10000000000000
```

### Running the CPU Solver (OpenMP)

Compile and run the CPU parallel trial-division searcher:
```bash
gcc -O3 -fopenmp almost_perfect_search.c -o almost_perfect_search -lm
./almost_perfect_search <limit>
```
