#ifndef APN_SOLVER_H
#define APN_SOLVER_H

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <math.h>

typedef struct {
    uint32_t k_low;
    uint32_t k_high;
    uint32_t s_low;
    uint32_t s_high;
    uint32_t max_prime_idx;
} GpuCandidate;

// Standard prime sieve limit
#define MAX_PRIMES 700000
static uint32_t primes[MAX_PRIMES];
static int prime_count = 0;

static void init_primes() {
    int limit = 10000000; // Sieve up to 10 million (approx 664,000 primes)
    bool* is_prime = (bool*)malloc(limit * sizeof(bool));
    for (int i = 0; i < limit; i++) is_prime[i] = true;
    is_prime[0] = is_prime[1] = false;
    for (int p = 2; p * p < limit; p++) {
        if (is_prime[p]) {
            for (int i = p * p; i < limit; i += p) {
                is_prime[i] = false;
            }
        }
    }
    prime_count = 0;
    for (int p = 2; p < limit; p++) {
        if (is_prime[p]) {
            if (prime_count < MAX_PRIMES) {
                primes[prime_count++] = p;
            } else {
                break;
            }
        }
    }
    free(is_prime);
}

static int get_prime(int idx) {
    return (int)primes[idx];
}


// 128-bit modular multiplication helper for Miller-Rabin
static inline uint64_t mul_mod(uint64_t a, uint64_t b, uint64_t m) {
    return (uint64_t)(((unsigned __int128)a * b) % m);
}

// Modular exponentiation helper
static inline uint64_t power_mod(uint64_t base, uint64_t exp, uint64_t mod) {
    uint64_t res = 1;
    base %= mod;
    while (exp > 0) {
        if (exp % 2 == 1) res = mul_mod(res, base, mod);
        base = mul_mod(base, base, mod);
        exp /= 2;
    }
    return res;
}

// Deterministic Miller-Rabin primality test for 64-bit integers
static bool is_prime_mr(uint64_t n) {
    if (n < 2) return false;
    if (n == 2 || n == 3) return true;
    if (n % 2 == 0) return false;

    uint64_t d = n - 1;
    int s = 0;
    while (d % 2 == 0) {
        d /= 2;
        s++;
    }

    // Bases for deterministic 64-bit Miller-Rabin
    static const uint64_t bases[] = {2, 3, 5, 7, 11, 13, 17, 19, 23, 29, 31, 37};
    int num_bases = sizeof(bases) / sizeof(bases[0]);

    for (int i = 0; i < num_bases; i++) {
        uint64_t a = bases[i];
        if (n <= a) break;

        uint64_t x = power_mod(a, d, n);
        if (x == 1 || x == n - 1) continue;

        bool composite = true;
        for (int r = 1; r < s; r++) {
            x = mul_mod(x, x, n);
            if (x == n - 1) {
                composite = false;
                break;
            }
        }
        if (composite) return false;
    }
    return true;
}

// Global search state for candidate generation
static int cand_count = 0;
static GpuCandidate* global_cands = NULL;
static int max_cands_limit = 0;
static uint64_t global_search_limit = 0;

static void backtrack_k4(int prime_idx, uint64_t current_k, int distinct_factors, 
                         uint64_t sigma_k2, uint64_t k2) {
    if (cand_count >= max_cands_limit) return;

    if (distinct_factors == 4) {
        // Calculate the maximum possible p5 index: 
        // 1. limit_p5: k4 * p5^2 < limit => p5 < sqrt(limit / k4)
        // 2. math_p5: if p5 > 3 * sigma(k4^2), then q = S5 / (2K - S5) < p5, so no solution exists.
        uint64_t limit_p5 = (uint64_t)sqrt((double)(global_search_limit / current_k));
        uint64_t math_p5 = 3 * sigma_k2;
        uint64_t max_p5 = (limit_p5 < math_p5) ? limit_p5 : math_p5;
        
        int max_idx = prime_idx;
        while (max_idx < prime_count && primes[max_idx] <= max_p5) {
            max_idx++;
        }
        
        GpuCandidate c;
        c.k_low = (uint32_t)(current_k & 0xffffffffULL);
        c.k_high = (uint32_t)(current_k >> 32ULL);
        c.s_low = (uint32_t)(sigma_k2 & 0xffffffffULL);
        c.s_high = (uint32_t)(sigma_k2 >> 32ULL);
        c.max_prime_idx = (uint32_t)(prime_idx - 1);
        c.max_prime_idx |= (uint32_t)((max_idx - 1) << 16); // High 16-bits store max target prime index
        global_cands[cand_count++] = c;
        return;
    }

    // Continue building k4
    for (int i = prime_idx; i < prime_count; i++) {
        uint64_t p = primes[i];
        // Ensure k4 * p_5 * p_6 < limit
        // Min possible p5 * p6 is p * (p+2)
        if (current_k * p * (p + 2) >= global_search_limit) {
            break;
        }

        uint64_t p_power = p;
        uint64_t p_power_sq = p * p;
        uint64_t term_sq = 1 + p + p_power_sq;

        while (current_k * p_power * (p_power * p * p) < global_search_limit) {
            uint64_t next_k = current_k * p_power;
            uint64_t next_k2 = k2 * p_power_sq;
            uint64_t next_sigma = sigma_k2 * term_sq;

            backtrack_k4(i + 1, next_k, distinct_factors + 1, next_sigma, next_k2);

            p_power *= p;
            p_power_sq *= p * p;
            term_sq += p_power_sq;
        }
    }
}

// Generate the list of k4 candidates
static int generate_gpu_candidates(uint64_t limit, GpuCandidate* candidates_out, int max_candidates) {
    if (prime_count == 0) {
        init_primes();
    }
    cand_count = 0;
    global_cands = candidates_out;
    max_cands_limit = max_candidates;
    global_search_limit = limit;

    // Start backtracking with odd primes (primes[1] = 3)
    backtrack_k4(1, 1, 0, 1, 1);
    return cand_count;
}

// Final verification of a candidate result on the CPU
static bool verify_solution(uint64_t k4, uint64_t p5, uint64_t p6) {
    if (p5 <= primes[0]) return false; // p5 must be odd
    if (p6 <= p5) return false;
    
    // Check primality of p5 and p6
    if (!is_prime_mr(p5) || !is_prime_mr(p6)) return false;

    uint64_t k = k4 * p5 * p6;
    unsigned __int128 k2 = (unsigned __int128)k * k;

    // Compute sigma(k^2)
    // S4 * (1 + p5 + p5^2) * (1 + p6 + p6^2)
    // S4 is sigma(k4^2)
    // Let's compute sigma(k4^2) directly to be absolutely sure
    unsigned __int128 temp = k4;
    unsigned __int128 sigma_k4_sq = 1;
    for (int i = 0; i < prime_count; i++) {
        uint64_t p = primes[i];
        if ((uint64_t)p * p > temp) break;
        if (temp % p == 0) {
            unsigned __int128 p_power = p;
            unsigned __int128 term = 1 + p + p * p;
            temp /= p;
            while (temp % p == 0) {
                p_power *= p;
                term += p_power * p_power;
                temp /= p;
            }
            sigma_k4_sq *= term;
        }
    }
    if (temp > 1) {
        sigma_k4_sq *= (1 + temp + temp * temp);
    }

    unsigned __int128 sigma_k2 = sigma_k4_sq * (1 + (unsigned __int128)p5 + (unsigned __int128)p5 * p5)
                                          * (1 + (unsigned __int128)p6 + (unsigned __int128)p6 * p6);

    return sigma_k2 == 2 * k2 - 1;
}

static void wgpu_dispatch_3d(void* ctx_ptr, void* pipeline_ptr, void* bind_group_ptr, int wx, int wy) {
    WGPUContext* ctx = (WGPUContext*)ctx_ptr;
    WGPUComputePipeline pipeline = (WGPUComputePipeline)pipeline_ptr;
    WGPUBindGroup bind_group = (WGPUBindGroup)bind_group_ptr;

    WGPUCommandEncoder encoder = wgpuDeviceCreateCommandEncoder(ctx->device, NULL);
    WGPUComputePassEncoder pass = wgpuCommandEncoderBeginComputePass(encoder, NULL);
    wgpuComputePassEncoderSetPipeline(pass, pipeline);
    wgpuComputePassEncoderSetBindGroup(pass, 0, bind_group, 0, NULL);
    wgpuComputePassEncoderDispatchWorkgroups(pass, wx, wy, 1);
    wgpuComputePassEncoderEnd(pass);
    wgpuComputePassEncoderRelease(pass);

    WGPUCommandBuffer cmd = wgpuCommandEncoderFinish(encoder, NULL);
    wgpuCommandEncoderRelease(encoder);
    wgpuQueueSubmit(ctx->queue, 1, &cmd);
    wgpuCommandBufferRelease(cmd);
}

#endif
