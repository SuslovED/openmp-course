/* cic.c — ДЗ2: перенос заряда частиц на сетку (Cloud-in-Cell), 1D и 2D.
 *
 *   ./cic V method [N] [sigma]
 *     V      — номер варианта 1..17 (задаёт размерность, сетку, распределение)
 *     method — seq | critical | atomic | private | reduction | custom | all | test
 *     N      — число частиц (0 или нет аргумента: 2e7 в 1D, 1e7 в 2D)
 *     sigma  — переопределить распределение: 0 = равномерное,
 *              >0 = гауссов сгусток ширины sigma*L в центре
 *
 * Вывод: RESULT <контрольная сумма>, TIME <с> — время только переноса заряда.
 * Режим test: все методы сравниваются с seq, код возврата 1 при ошибке.
 * Функции-стратегии возвращают 0 (успех), 1 (ошибка), NOT_IMPL (не реализовано).
 */
#include <math.h>
#include <omp.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* ---------- варианты ---------- */
typedef struct { int dim; int m; char dist; } variant_t;
static const variant_t VARIANTS[18] = {
    {0, 0, 0},
    {1, 1024, 'U'}, {1, 1024, 'G'}, {1, 65536, 'U'}, {1, 65536, 'G'}, {1, 65536, 'C'},
    {1, 1048576, 'U'}, {1, 1048576, 'G'}, {1, 1048576, 'C'},
    {2, 64, 'U'}, {2, 64, 'G'}, {2, 512, 'U'}, {2, 512, 'G'}, {2, 512, 'C'},
    {2, 2048, 'U'}, {2, 2048, 'G'}, {2, 2048, 'C'}, {2, 128, 'C'}};

/* ---------- детерминированный ГСЧ по индексу ---------- */
static inline uint64_t mix(uint64_t x)
{
    x += 0x9E3779B97F4A7C15ULL;
    x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ULL;
    x = (x ^ (x >> 27)) * 0x94D049BB133111EBULL;
    return x ^ (x >> 31);
}
static inline double u01(uint64_t k) { return (mix(k) >> 11) * 0x1.0p-53; }
static inline double gauss(uint64_t k)
{
    double r = sqrt(-2.0 * log(1.0 - u01(2 * k)));
    return r * cos(2.0 * M_PI * u01(2 * k + 1));
}
static inline double wrap(double s, int m)
{
    s = fmod(s, (double)m);
    if (s < 0) s += m;
    if (s >= m) s = 0.0;
    return s;
}

/* координата частицы p по оси axis в единицах шага сетки, [0, m) */
static double coord(long p, int axis, int m, char dist, double sigma)
{
    uint64_t k = (uint64_t)p * 4 + axis * 2 + 0x1234567ULL;
    switch (dist) {
    case 'U': return wrap(u01(k) * m, m);
    case 'G': return wrap(0.5 * m + sigma * m * gauss(k), m);
    default: {                                       /* 'C': 8 кластеров */
        int c = (int)(mix((uint64_t)p ^ 0xC1u) % 8);
        double center = u01(1000 + 2 * c + axis) * m;
        return wrap(center + 0.005 * m * gauss(k), m);
    }
    }
}

/* ---------- данные задачи ---------- */
typedef struct {
    int dim, m;
    long np;
    double *x, *y;          /* y == NULL в 1D */
    size_t ng;              /* число узлов сетки: m или m*m */
} problem_t;

/* Вклад одной частицы: 2 узла в 1D, 4 узла в 2D (периодическая сетка).
   Эту функцию НЕЛЬЗЯ вызывать параллельно для одной сетки без защиты. */
static inline void deposit_one(const problem_t *P, long p, double *rho)
{
    int m = P->m;
    double sx = P->x[p];
    int i = (int)sx;
    double wx = sx - i;
    int i1 = (i + 1 == m) ? 0 : i + 1;
    if (P->dim == 1) {
        rho[i] += 1.0 - wx;
        rho[i1] += wx;
    } else {
        double sy = P->y[p];
        int j = (int)sy;
        double wy = sy - j;
        int j1 = (j + 1 == m) ? 0 : j + 1;
        rho[(size_t)i * m + j] += (1.0 - wx) * (1.0 - wy);
        rho[(size_t)i * m + j1] += (1.0 - wx) * wy;
        rho[(size_t)i1 * m + j] += wx * (1.0 - wy);
        rho[(size_t)i1 * m + j1] += wx * wy;
    }
}

/* ---------- стратегии ---------- */
#define NOT_IMPL 2
static int dep_seq(const problem_t *P, double *rho)
{
    for (long p = 0; p < P->np; p++) deposit_one(P, p, rho);
    return 0;
}

static int dep_critical(const problem_t *P, double *rho)
{
    #pragma omp parallel for
    for (long p = 0; p < P->np; p++) {
        #pragma omp critical
        deposit_one(P, p, rho);
    }
    return 0;
}

static int dep_atomic(const problem_t *P, double *rho)
{
    #pragma omp parallel for
    for (long p = 0; p < P->np; p++) {
        int m = P->m;
        double sx = P->x[p];
        int i = (int)sx;
        double wx = sx - i;
        int i1 = (i + 1 == m) ? 0 : i + 1;
        if (P->dim == 1) {
            #pragma omp atomic update
            rho[i] += 1.0 - wx;
            #pragma omp atomic update
            rho[i1] += wx;
        } else {
            double sy = P->y[p];
            int j = (int)sy;
            double wy = sy - j;
            int j1 = (j + 1 == m) ? 0 : j + 1;
            #pragma omp atomic update
            rho[(size_t)i * m + j] += (1.0 - wx) * (1.0 - wy);
            #pragma omp atomic update
            rho[(size_t)i * m + j1] += (1.0 - wx) * wy;
            #pragma omp atomic update
            rho[(size_t)i1 * m + j] += wx * (1.0 - wy);
            #pragma omp atomic update
            rho[(size_t)i1 * m + j1] += wx * wy;
        }
    }
    return 0;
}

static double private_deposit_seconds, private_merge_seconds;

static int dep_private(const problem_t *P, double *rho)
{
    int capacity = omp_get_max_threads();
    double *grids = malloc((size_t)capacity * P->ng * sizeof *grids);
    if (!grids) return 1;

    double start = omp_get_wtime();
    #pragma omp parallel
    {
        int threads = omp_get_num_threads();
        double *local = grids + (size_t)omp_get_thread_num() * P->ng;
        memset(local, 0, P->ng * sizeof *local);
        #pragma omp for
        for (long p = 0; p < P->np; p++) deposit_one(P, p, local);

        /* Один и тот же поток ставит обе отметки фазы слияния. */
        #pragma omp masked
        private_deposit_seconds = omp_get_wtime() - start;
        #pragma omp barrier

        #pragma omp for
        for (size_t g = 0; g < P->ng; g++) {
            double sum = 0.0;
            for (int t = 0; t < threads; t++) sum += grids[(size_t)t * P->ng + g];
            rho[g] = sum;
        }
        #pragma omp masked
        private_merge_seconds = omp_get_wtime() - start - private_deposit_seconds;
    }
    free(grids);
    return 0;
}

static int dep_reduction(const problem_t *P, double *rho)
{
    size_t ng = P->ng;
    #pragma omp parallel for reduction(+ : rho[:ng])
    for (long p = 0; p < P->np; p++) deposit_one(P, p, rho);
    return 0;
}

/* UCLA cgppost2l, adapted to double and packed tiles.
   Original source and BSD license are in review/. */
static void deposit_tiles(const double *ppart, double *q, const long *offsets,
                          int mx, int my, int nxv, int nyv, int mx1, int mxy1)
{
   const double qm = 1.0;
#define MXV             33
#define MYV             33
   int noff, moff, mxv;
   int i, j, k, nn, mm;
   double x, y, dxp, dyp, amx, amy;
   double sq[MXV*MYV];
   mxv = mx + 1;
/* loop over tiles */
#pragma omp parallel for \
private(i,j,k,noff,moff,nn,mm,x,y,dxp,dyp,amx,amy,sq)
   for (k = 0; k < mxy1; k++) {
      noff = k/mx1;
      moff = my*noff;
      noff = mx*(k - mx1*noff);
/* zero out local accumulator */
      for (j = 0; j < mxv*(my+1); j++) {
         sq[j] = 0.0f;
      }
/* loop over particles in tile */
      for (long p = offsets[k]; p < offsets[k + 1]; p++) {
/* find interpolation weights */
         x = ppart[2*p];
         y = ppart[2*p+1];
         nn = x;
         mm = y;
         dxp = qm*(x - (double) nn);
         dyp = y - (double) mm;
         nn = nn - noff + mxv*(mm - moff);
         amx = qm - dxp;
         amy = 1.0f - dyp;
/* deposit charge within tile to local accumulator */
         x = sq[nn] + amx*amy;
         y = sq[nn+1] + dxp*amy;
         sq[nn] = x;
         sq[nn+1] = y;
         nn += mxv;
         x = sq[nn] + amx*dyp;
         y = sq[nn+1] + dxp*dyp;
         sq[nn] = x;
         sq[nn+1] = y;
      }
/* deposit charge to interior points in global array */
      nn = nxv - noff;
      mm = nyv - moff;
      nn = mx < nn ? mx : nn;
      mm = my < mm ? my : mm;
      for (j = 1; j < mm; j++) {
         for (i = 1; i < nn; i++) {
            q[i+noff+nxv*(j+moff)] += sq[i+mxv*j];
         }
      }
/* deposit charge to edge points in global array */
      mm = nyv - moff;
      mm = my+1 < mm ? my+1 : mm;
      for (i = 1; i < nn; i++) {
#pragma omp atomic
         q[i+noff+nxv*moff] += sq[i];
         if (mm > my) {
#pragma omp atomic
            q[i+noff+nxv*(mm+moff-1)] += sq[i+mxv*(mm-1)];
         }
      }
      nn = nxv - noff;
      nn = mx+1 < nn ? mx+1 : nn;
      for (j = 0; j < mm; j++) {
#pragma omp atomic
         q[noff+nxv*(j+moff)] += sq[mxv*j];
         if (nn > mx) {
#pragma omp atomic
            q[nn+noff-1+nxv*(j+moff)] += sq[nn-1+mxv*j];
         }
      }
   }
#undef MXV
#undef MYV
}

static int particle_tile(const problem_t *P, long p, int side, int width)
{
    return (int)P->x[p] / side + width * ((int)P->y[p] / side);
}

static int dep_custom(const problem_t *P, double *rho)
{
    if (P->dim == 1) return NOT_IMPL;

    const int side = 32;
    int width = (P->m + side - 1) / side;
    int tiles = width * width;
    int stride = P->m + 1;
    long *offsets = calloc((size_t)tiles + 1, sizeof *offsets);
    long *next = malloc((size_t)tiles * sizeof *next);
    double *particles = malloc((size_t)P->np * 2 * sizeof *particles);
    double *guarded = calloc((size_t)stride * stride, sizeof *guarded);
    int failed = !offsets || !next || !particles || !guarded;
    if (!failed) {
        for (long p = 0; p < P->np; p++)
            offsets[particle_tile(P, p, side, width) + 1]++;
        for (int k = 0; k < tiles; k++) offsets[k + 1] += offsets[k];
        memcpy(next, offsets, (size_t)tiles * sizeof *next);
        for (long p = 0; p < P->np; p++) {
            long slot = next[particle_tile(P, p, side, width)]++;
            particles[2 * slot] = P->x[p];
            particles[2 * slot + 1] = P->y[p];
        }

        deposit_tiles(particles, guarded, offsets, side, side, stride, stride,
                      width, tiles);

        #pragma omp parallel for
        for (int i = 0; i < P->m; i++) {
            for (int j = 0; j < P->m; j++) {
                double sum = guarded[(size_t)j * stride + i];
                if (i == 0) sum += guarded[(size_t)j * stride + P->m];
                if (j == 0) sum += guarded[(size_t)P->m * stride + i];
                if (i == 0 && j == 0) sum += guarded[(size_t)P->m * stride + P->m];
                rho[(size_t)i * P->m + j] = sum;
            }
        }
    }
    free(offsets); free(next); free(particles); free(guarded);
    return failed;
}

/* ---------- инфраструктура ---------- */
typedef int (*dep_fn)(const problem_t *, double *);
static const char *NAMES[] = {"seq", "critical", "atomic", "private", "reduction", "custom"};
static dep_fn FNS[] = {dep_seq, dep_critical, dep_atomic, dep_private, dep_reduction, dep_custom};
#define NMETH 6

static double checksum(const problem_t *P, const double *rho)
{
    double s = 0.0;                    /* «первый момент» — чувствителен к положению */
    for (size_t g = 0; g < P->ng; g++) s += (double)(g % 1000) * rho[g];
    return s / P->np;
}

static double max_diff(const problem_t *P, const double *a, const double *b)
{
    double d = 0.0;
    for (size_t g = 0; g < P->ng; g++) d = fmax(d, fabs(a[g] - b[g]));
    return d;
}

int main(int argc, char **argv)
{
    if (argc < 3) {
        fprintf(stderr, "использование: %s V method [N] [sigma]\n", argv[0]);
        return 2;
    }
    int V = atoi(argv[1]);
    if (V < 1 || V > 17) { fprintf(stderr, "V должен быть 1..17\n"); return 2; }
    const char *method = argv[2];
    variant_t var = VARIANTS[V];
    problem_t P = {.dim = var.dim, .m = var.m};
    P.np = (argc > 3) ? (long)atof(argv[3]) : 0;
    if (P.np <= 0) P.np = (var.dim == 1) ? 20000000L : 10000000L;
    char dist = var.dist;
    double sigma = 0.02;
    if (argc > 4) {
        sigma = atof(argv[4]);
        dist = sigma > 0 ? 'G' : 'U';
    }
    P.ng = (var.dim == 1) ? (size_t)var.m : (size_t)var.m * var.m;

    P.x = malloc(P.np * sizeof *P.x);
    P.y = (P.dim == 2) ? malloc(P.np * sizeof *P.y) : NULL;
    if (!P.x || (P.dim == 2 && !P.y)) {
        free(P.x); free(P.y);
        return 1;
    }
    #pragma omp parallel for
    for (long p = 0; p < P.np; p++) {
        P.x[p] = coord(p, 0, P.m, dist, sigma);
        if (P.dim == 2) P.y[p] = coord(p, 1, P.m, dist, sigma);
    }

    double *rho = malloc(P.ng * sizeof *rho);
    double *ref = calloc(P.ng, sizeof *ref);
    if (!rho || !ref) {
        free(P.x); free(P.y); free(rho); free(ref);
        return 1;
    }
    int profile = strcmp(method, "private-profile") == 0;
    if (profile) method = "private";
    int test = strcmp(method, "test") == 0, all = strcmp(method, "all") == 0;
    printf("V=%d: %dD, сетка %d%s, частиц %ld, распределение %c", V, P.dim, P.m,
           P.dim == 2 ? "^2" : "", P.np, dist);
    if (dist == 'G') printf(" (sigma=%g)", sigma);
    printf(", потоков %d\n", omp_get_max_threads());

    if (test || all) dep_seq(&P, ref);
    /* допуск: другой порядок сложения меняет младшие биты */
    double tol = 1e-12 * (double)P.np + 1e-9;
    int failed = 0, found = 0;
    for (int k = 0; k < NMETH; k++) {
        if (!test && !all && strcmp(method, NAMES[k]) != 0) continue;
        found = 1;
        memset(rho, 0, P.ng * sizeof *rho);
        double t0 = omp_get_wtime();
        int rc = FNS[k](&P, rho);
        double t = omp_get_wtime() - t0;
        if (rc == NOT_IMPL) {
            printf("%-10s не реализовано%s\n", NAMES[k], k == 5 ? " (необязательный метод)" : "");
            if (k != 5 || (!all && !test)) failed = 1;
            continue;
        }
        if (rc) { printf("%-10s ошибка выполнения\n", NAMES[k]); failed = 1; continue; }
        if (test || all) {
            double d = max_diff(&P, rho, ref);
            int ok = d <= tol;
            failed |= !ok;
            printf("%-10s %8.4f с  max|rho-ref| = %.2e  %s\n", NAMES[k], t, d, ok ? "OK" : "ОШИБКА");
        } else {
            printf("%-10s %8.4f с", NAMES[k], t);
            printf("\nRESULT %.10f\nTIME %.6f\n", checksum(&P, rho), t);
            if (profile) printf("DEPOSIT %.9f\nMERGE %.9f\n",
                                private_deposit_seconds, private_merge_seconds);
        }
    }
    if (!found) { fprintf(stderr, "неизвестный метод %s\n", method); failed = 2; }
    free(P.x); free(P.y); free(rho); free(ref);
    return failed;
}
