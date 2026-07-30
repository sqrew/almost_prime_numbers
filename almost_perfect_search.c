#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <time.h>
#include <math.h>

#ifdef _OPENMP
#include <omp.h>
#endif

// Global primes array
static uint32_t* primes = NULL;
static int prime_count = 0;

// Sieve of Eratosthenes to generate primes up to a dynamic limit
void init_primes(uint64_t limit) {
    printf("[Init] Sieving primes up to %llu...\n", (unsigned long long)limit);
    bool* is_prime = malloc(limit * sizeof(bool));
    if (!is_prime) {
        fprintf(stderr, "[Error] Failed to allocate memory for prime sieve.\n");
        exit(1);
    }
    memset(is_prime, true, limit * sizeof(bool));
    if (limit > 0) is_prime[0] = false;
    if (limit > 1) is_prime[1] = false;
    
    for (uint64_t p = 2; p * p < limit; p++) {
        if (is_prime[p]) {
            for (uint64_t i = p * p; i < limit; i += p) {
                is_prime[i] = false;
            }
        }
    }
    
    // Count primes
    int count = 0;
    for (uint64_t p = 2; p < limit; p++) {
        if (is_prime[p]) count++;
    }
    
    primes = malloc(count * sizeof(uint32_t));
    if (!primes) {
        fprintf(stderr, "[Error] Failed to allocate memory for primes array.\n");
        exit(1);
    }
    
    prime_count = 0;
    for (uint64_t p = 2; p < limit; p++) {
        if (is_prime[p]) {
            primes[prime_count++] = p;
        }
    }
    free(is_prime);
    printf("[Init] Generated %d primes. Largest prime: %u\n", prime_count, primes[prime_count - 1]);
}

// Print __int128 decimal string helper
void print_u128(unsigned __int128 n) {
    char buf[50];
    int idx = 49;
    buf[idx] = '\0';
    if (n == 0) {
        printf("0");
        return;
    }
    while (n > 0) {
        buf[--idx] = '0' + (int)(n % 10);
        n /= 10;
    }
    printf("%s", &buf[idx]);
}

// Recursive search function for a single thread
void search_branch(int prime_idx, uint64_t current_k, int distinct_factors, 
                   unsigned __int128 sigma_k2, unsigned __int128 k2, 
                   uint64_t* thread_candidates, uint64_t limit) {
    if (current_k >= limit) {
        return;
    }

    if (distinct_factors >= 6) {
        (*thread_candidates)++;
        
        // Almost perfect check: sigma(k^2) == 2 * k^2 - 1
        if (sigma_k2 == 2 * k2 - 1) {
            #pragma omp critical
            {
                printf("\n==================================================\n");
                printf("FOUND ODD ALMOST PERFECT NUMBER!\n");
                printf("k   = %llu\n", (unsigned long long)current_k);
                printf("k^2 = ");
                print_u128(k2);
                printf("\nsigma(k^2) = ");
                print_u128(sigma_k2);
                printf("\n==================================================\n");
            }
        }
    }

    // Recurse over subsequent prime factors
    for (int i = prime_idx; i < prime_count; i++) {
        uint64_t p = primes[i];
        if (current_k * p >= limit) {
            break; // Sorted primes: all remaining will exceed limit
        }

        uint64_t p_power = p;
        unsigned __int128 p_power_sq = (unsigned __int128)p * p;
        unsigned __int128 term_sq = 1 + p + p_power_sq;
        
        while (current_k * p_power < limit) {
            uint64_t next_k = current_k * p_power;
            unsigned __int128 next_k2 = k2 * p_power_sq;
            unsigned __int128 next_sigma = sigma_k2 * term_sq;

            search_branch(i + 1, next_k, distinct_factors + 1, next_sigma, next_k2, thread_candidates, limit);

            p_power *= p;
            p_power_sq *= (unsigned __int128)p * p;
            term_sq += p_power_sq;
        }
    }
}

int main(int argc, char* argv[]) {
    uint64_t limit = 10000000000ULL; // Default to 10^10
    if (argc > 1) {
        limit = strtoull(argv[1], NULL, 10);
    }
    
    printf("==================================================\n");
    printf("Odd Almost Perfect Number Parallel Search\n");
    printf("Target search limit: k < %llu (n = k^2 < ", (unsigned long long)limit);
    print_u128((unsigned __int128)limit * limit);
    printf(")\n");
    printf("==================================================\n");

    // Dynamic sieve limit: largest possible prime factor in a valid candidate is limit / 15015
    // where 15015 = 3 * 5 * 7 * 11 * 13 (smallest product of 5 odd primes)
    uint64_t sieve_limit = limit / 15015;
    if (sieve_limit < 100) sieve_limit = 100; // Sanity check for small limits
    
    init_primes(sieve_limit);
    
    // Find index of prime factors where we can stop the outer loop
    // A prime p1 cannot start a candidate if p1 * 5 * 7 * 11 * 13 * 17 >= limit
    // which simplifies to p1 * 85085 >= limit
    uint64_t max_p1 = limit / 85085;
    int first_prime_limit_idx = 0;
    while (first_prime_limit_idx < prime_count && primes[first_prime_limit_idx] <= max_p1) {
        first_prime_limit_idx++;
    }
    printf("[Search] Outer loop will check primes up to index %d (max prime: %u)\n", 
           first_prime_limit_idx, first_prime_limit_idx > 0 ? primes[first_prime_limit_idx - 1] : 0);

    uint64_t total_candidates = 0;
    double start_time = omp_get_wtime();

    #pragma omp parallel reduction(+:total_candidates)
    {
        uint64_t thread_candidates = 0;
        
        #pragma omp for schedule(dynamic, 1)
        for (int i = 1; i < first_prime_limit_idx; i++) { // Skip primes[0] = 2 (even)
            uint64_t p = primes[i];
            
            uint64_t p_power = p;
            unsigned __int128 p_power_sq = (unsigned __int128)p * p;
            unsigned __int128 term_sq = 1 + p + p_power_sq;
            
            while (p_power < limit) {
                search_branch(i + 1, p_power, 1, term_sq, p_power_sq, &thread_candidates, limit);
                p_power *= p;
                p_power_sq *= (unsigned __int128)p * p;
                term_sq += p_power_sq;
            }
        }
        total_candidates += thread_candidates;
    }

    double end_time = omp_get_wtime();
    double elapsed = end_time - start_time;

    printf("\n[Search] Completed in %.4f seconds.\n", elapsed);
    printf("[Search] Total candidates evaluated: %llu\n", (unsigned long long)total_candidates);
    if (elapsed > 0) {
        printf("[Search] Check rate: %.2f million candidates / sec\n", (total_candidates / 1e6) / elapsed);
    }
    printf("==================================================\n");

    free(primes);
    return 0;
}
