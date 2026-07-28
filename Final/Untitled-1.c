#include <stdlib.h>
#include <stdio.h>
#include <time.h>

#define N 1000
#define M 1000
#define I 1000

void scale(int n, int m, int array[n][m], int scale) {
    // --- EXPERIMENT A: ROW-MAJOR (FAST) ---
    // This goes row by row. Matches how C stores data.
    // UNCOMMENT THESE 3 LINES FOR FIRST RUN:
    for (int i = 0; i < n; i++) {
       for (int j = 0; j < m; j++) {
           array[i][j] = array[i][j] * scale;
       }
    }

    // --- EXPERIMENT B: COLUMN-MAJOR (SLOW) ---
    // This jumps through memory (striding). Bad for cache.
    // UNCOMMENT THESE 3 LINES FOR SECOND RUN:
    /*
    for (int j = 0; j < m; j++) {
       for (int i = 0; i < n; i++) {
           array[i][j] = array[i][j] * scale;
       }
    }
    */
}

int main(int argc, char **argv) {
    // Allocate memory
    // Note: For very large arrays, static allocation like this might blow the stack
    // on some systems, but for 1000x1000 it is usually fine.
    static int array[N][M];

    // Initialize array
    for (int i=0; i<N; i++) {
        for (int j=0; j<M; j++) {
            array[i][j] = i*N+j;
        }
    }

    printf("Starting experiment...\n");
    clock_t start = clock(); // START EXPERIMENT

    for (int i=0; i<I; i++) {
        scale(N,M,array,100);
    }

    clock_t end = clock(); // END EXPERIMENT
    
    clock_t total_cycles = (end - start);
    double total_time = ((double)total_cycles)/CLOCKS_PER_SEC;
    
    printf("Total time (s) is %f\n", total_time);
    
    return 0;
}