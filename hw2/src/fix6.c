/* Исправление фрагмента hunt6. */
#include <math.h>
#include <omp.h>
#include <stdio.h>
#include <stdlib.h>

int main(int argc, char **argv)
{
    long n = (argc > 1) ? atol(argv[1]) : 4000000L;
    int sweeps = (argc > 2) ? atoi(argv[2]) : 20;
    double *u = malloc(n * sizeof *u);
    for (long i = 0; i < n; i++) u[i] = sin(0.01 * i) + ((i * 7919) % 13) * 0.1;

    const long block_size = 4096;
    long blocks = n > 2 ? (n - 3) / block_size + 1 : 0;
    size_t stride = (size_t)blocks + 1;
    size_t rows = sweeps > 0 ? (size_t)sweeps + 1 : 1;
    char *done = calloc(rows * stride, 1);
    if (!done) {
        free(u);
        return 1;
    }

    double t0 = omp_get_wtime();
    #pragma omp parallel
    #pragma omp single
    {
        for (int s = 0; s < sweeps; s++) {
            for (long block = 1; block <= blocks; block++) {
                size_t row = (size_t)(s + 1) * stride;
                size_t current = row + block;
                size_t prev_right = current - stride + (block < blocks);
                long begin = 1 + (block - 1) * block_size;
                long end = begin + block_size;
                if (end > n - 1) end = n - 1;

                /* Слева нужны новые значения, справа — значения прошлого прохода. */
                #pragma omp task depend(in : done[current - 1], done[prev_right]) \
                                 depend(out : done[current])
                for (long i = begin; i < end; i++)
                    u[i] = 0.25 * u[i - 1] + 0.5 * u[i] + 0.25 * u[i + 1];
            }
        }
    }
    double t1 = omp_get_wtime();

    double cs = 0.0;
    for (long i = 0; i < n; i++) cs += u[i] * (double)(i % 100);
    printf("контрольная сумма %.12e\nRESULT %.12e\nTIME %.6f\n", cs, cs, t1 - t0);
    free(done);
    free(u);
    return 0;
}
