/*
 * trans.c - Matrix transpose B = A^T
 *
 * Each transpose function must have a prototype of the form:
 * void trans(int M, int N, int A[N][M], int B[M][N]);
 *
 * A transpose function is evaluated by counting the number of misses
 * on a 1KB direct mapped cache with a block size of 32 bytes.
 */
#include <stdio.h>
#include "cachelab.h"

int is_transpose(int M, int N, int A[N][M], int B[M][N]);

/*
 * transpose_submit - This is the solution transpose function that you
 *     will be graded on for Part B of the assignment. Do not change
 *     the description string "Transpose submission", as the driver
 *     searches for that string to identify the transpose function to
 *     be graded.
 *
 * The cache is 32 sets x 1 line x 32 bytes, so one line holds 8 ints.
 * Blocking is therefore done in 8x8 tiles: a tile of A is 8 rows of one
 * line each, and the matching tile of B is 8 rows of one line each, so a
 * tile needs 16 lines and the 32-set cache holds two tiles at a time.
 */
char transpose_submit_desc[] = "Transpose submission";
void transpose_submit(int M, int N, int A[N][M], int B[M][N])
{
    int i, j, k, l;
    int t0, t1, t2, t3, t4, t5, t6, t7;

    if (M == 32 && N == 32) {
        /*
         * 8x8 tiles.  All eight elements of a row are read into registers
         * before the column of B is written, so a diagonal tile does not
         * evict the A line it is still copying.
         */
        for (i = 0; i < 32; i += 8) {
            for (j = 0; j < 32; j += 8) {
                for (k = 0; k < 8; k++) {
                    t0 = A[i + k][j + 0];
                    t1 = A[i + k][j + 1];
                    t2 = A[i + k][j + 2];
                    t3 = A[i + k][j + 3];
                    t4 = A[i + k][j + 4];
                    t5 = A[i + k][j + 5];
                    t6 = A[i + k][j + 6];
                    t7 = A[i + k][j + 7];
                    B[j + 0][i + k] = t0;
                    B[j + 1][i + k] = t1;
                    B[j + 2][i + k] = t2;
                    B[j + 3][i + k] = t3;
                    B[j + 4][i + k] = t4;
                    B[j + 5][i + k] = t5;
                    B[j + 6][i + k] = t6;
                    B[j + 7][i + k] = t7;
                }
            }
        }
    } else if (M == 64 && N == 64) {
        /*
         * 8x8 tiles again, but a row of a 64-wide matrix is 8 lines, so a
         * whole tile does not fit next to its counterpart.  Each tile is
         * split into four 4x4 quadrants.  The first four rows of A are
         * copied into the top-left quadrant of the B tile; the right half
         * is parked temporarily in the top-right quadrant, and the second
         * pass moves it where it belongs while filling the bottom half.
         */
        for (i = 0; i < 64; i += 8) {
            for (j = 0; j < 64; j += 8) {
                for (k = 0; k < 4; k++) {
                    t0 = A[i + k][j + 0];
                    t1 = A[i + k][j + 1];
                    t2 = A[i + k][j + 2];
                    t3 = A[i + k][j + 3];
                    t4 = A[i + k][j + 4];
                    t5 = A[i + k][j + 5];
                    t6 = A[i + k][j + 6];
                    t7 = A[i + k][j + 7];
                    B[j + 0][i + k] = t0;
                    B[j + 1][i + k] = t1;
                    B[j + 2][i + k] = t2;
                    B[j + 3][i + k] = t3;
                    B[j + 0][i + k + 4] = t4;
                    B[j + 1][i + k + 4] = t5;
                    B[j + 2][i + k + 4] = t6;
                    B[j + 3][i + k + 4] = t7;
                }
                for (k = 0; k < 4; k++) {
                    t0 = B[j + k][i + 4];
                    t1 = B[j + k][i + 5];
                    t2 = B[j + k][i + 6];
                    t3 = B[j + k][i + 7];
                    B[j + k][i + 4] = A[i + 4][j + k];
                    B[j + k][i + 5] = A[i + 5][j + k];
                    B[j + k][i + 6] = A[i + 6][j + k];
                    B[j + k][i + 7] = A[i + 7][j + k];
                    B[j + k + 4][i + 0] = t0;
                    B[j + k + 4][i + 1] = t1;
                    B[j + k + 4][i + 2] = t2;
                    B[j + k + 4][i + 3] = t3;
                    B[j + k + 4][i + 4] = A[i + 4][j + k + 4];
                    B[j + k + 4][i + 5] = A[i + 5][j + k + 4];
                    B[j + k + 4][i + 6] = A[i + 6][j + k + 4];
                    B[j + k + 4][i + 7] = A[i + 7][j + k + 4];
                }
            }
        }
    } else {
        /*
         * 61x67: neither side is a multiple of 8, so the tile loops need
         * bounds checks.  16x16 tiles work better here because a tile of
         * the 61-column matrix still only spans a few sets.
         */
        for (i = 0; i < N; i += 16) {
            for (j = 0; j < M; j += 16) {
                for (k = i; k < i + 16 && k < N; k++) {
                    for (l = j; l < j + 16 && l < M; l++) {
                        B[l][k] = A[k][l];
                    }
                }
            }
        }
    }
}

/*
 * You can define additional transpose functions below. We've defined
 * a simple one below to help you get started.
 */

/*
 * trans - A simple baseline transpose function, not optimized for the cache.
 */
char trans_desc[] = "Simple row-wise scan transpose";
void trans(int M, int N, int A[N][M], int B[M][N])
{
    int i, j, tmp;

    for (i = 0; i < N; i++) {
        for (j = 0; j < M; j++) {
            tmp = A[i][j];
            B[j][i] = tmp;
        }
    }

}

/*
 * registerFunctions - This function registers your transpose
 *     functions with the driver.  At runtime, the driver will
 *     evaluate each of the registered functions and summarize their
 *     performance. This is a handy way to experiment with different
 *     transpose strategies.
 */
void registerFunctions()
{
    /* Register your solution function */
    registerTransFunction(transpose_submit, transpose_submit_desc);

    /* Register any additional transpose functions */
    registerTransFunction(trans, trans_desc);

}

/*
 * is_transpose - This helper function checks if B is the transpose of
 *     A. You can check the correctness of your transpose by calling
 *     it before returning from the transpose function.
 */
int is_transpose(int M, int N, int A[N][M], int B[M][N])
{
    int i, j;

    for (i = 0; i < N; i++) {
        for (j = 0; j < M; ++j) {
            if (A[i][j] != B[j][i]) {
                return 0;
            }
        }
    }
    return 1;
}
