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
    double t0 = omp_get_wtime();
    if (blocks > 0 && sweeps > 0) {
        long last_wave = 2L * (sweeps - 1) + blocks - 1;
        #pragma omp parallel
        for (long wave = 0; wave <= last_wave; wave++) {
            long first_sweep = wave >= blocks ? (wave - blocks + 2) / 2 : 0;
            long last_sweep = wave / 2 < sweeps ? wave / 2 : sweeps - 1;

            /* Для w = 2*s + block левый блок текущего прохода и правый
               блок предыдущего прохода лежат в волне w-1. Барьер
               после omp for завершает обе зависимости. */
            #pragma omp for schedule(static)
            for (long s = first_sweep; s <= last_sweep; s++) {
                long block = wave - 2 * s;
                long begin = 1 + block * block_size;
                long end = begin + block_size;
                if (end > n - 1) end = n - 1;

                for (long i = begin; i < end; i++)
                    u[i] = 0.25 * u[i - 1] + 0.5 * u[i] + 0.25 * u[i + 1];
            }
        }
    }
    double t1 = omp_get_wtime();

    double cs = 0.0;
    for (long i = 0; i < n; i++) cs += u[i] * (double)(i % 100);
    printf("контрольная сумма %.12e\nRESULT %.12e\nTIME %.6f\n", cs, cs, t1 - t0);
    free(u);
    return 0;
}
