// SPDX-License-Identifier: GPL-3.0-only
// Minimal RISC-V Timing Test
// Uses only basic instructions to avoid compatibility issues

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <time.h>

typedef uint64_t u64;

static inline u64 get_cycles(void) {
    u64 cycles;
    asm volatile ("rdcycle %0" : "=r" (cycles));
    return cycles;
}

int main(void) {
    printf("=== RISC-V Timing Test ===\n");
    printf("Architecture: RISC-V 64-bit\n");
    printf("Test: Basic cycle measurement\n\n");
    
    // Test 1: Simple cycle measurement
    printf("Test 1: rdcycle instruction\n");
    for (int i = 0; i < 10; i++) {
        u64 start = get_cycles();
        u64 end = get_cycles();
        u64 diff = end - start;
        printf("  Iteration %d: %lu cycles\n", i, diff);
    }
    
    // Test 2: Memory access timing
    printf("\nTest 2: Memory access\n");
    volatile char buffer[4096];
    
    // Initialize
    for (int i = 0; i < 4096; i++) {
        buffer[i] = (char)i;
    }
    
    u64 total_same = 0;
    u64 total_diff = 0;
    
    for (int iter = 0; iter < 100; iter++) {
        // Same cache line
        u64 start1 = get_cycles();
        volatile char c1 = buffer[0];
        volatile char c2 = buffer[1];
        u64 end1 = get_cycles();
        total_same += (end1 - start1);
        
        // Different cache line (64 bytes apart)
        u64 start2 = get_cycles();
        volatile char c3 = buffer[0];
        volatile char c4 = buffer[4096];  // Different page
        u64 end2 = get_cycles();
        total_diff += (end2 - start2);
        
        (void)c1; (void)c2; (void)c3; (void)c4;
    }
    
    printf("  Same cache line: avg %.2f cycles\n", total_same / 100.0);
    printf("  Different page:   avg %.2f cycles\n", total_diff / 100.0);
    
    // Test 3: Loop timing
    printf("\nTest 3: Loop overhead\n");
    u64 loop_start = get_cycles();
    u64 sum = 0;
    for (int i = 0; i < 1000; i++) {
        sum += i;
    }
    u64 loop_end = get_cycles();
    printf("  1000 iterations: %lu cycles (sum=%lu)\n", loop_end - loop_start, sum);
    
    printf("\n=== Test Complete ===\n");
    return 0;
}
