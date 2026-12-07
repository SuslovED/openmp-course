/*
 * Адаптация OpenMP Exercise 4: Heat, Rolf Rabenseifner (HLRS),
 * слайды 106–109: один регион вокруг шагов, вычисление и копирование
 * слоя разными omp for.
 * https://fs.hlrs.de/projects/par/events/2025/PAR/openmp-intro13.pdf#page=109
 *
 * Встроено в heat.c: используем формулу, диапазоны и смешанные ГУ ДЗ3.
 * Вместо остановки по изменению поля выполняем фиксированное число шагов.
 */
static double *solve_external(const grid_t *g, int steps, double *u, double *un)
{
    #pragma omp parallel
    {
        for (int s = 0; s < steps; s++) {
            if (g->bc == 'M') {
                #pragma omp for schedule(static)
                for (int k = 0; k <= g->n; k++)
                    ghost_pair(g, u, k);
            }

            #pragma omp for schedule(static)
            for (int i = 1; i <= g->last; i++)
                update_row(g, u, un, i);

            #pragma omp for schedule(static)
            for (int i = 1; i <= g->last; i++)
                memcpy(&AT(g, u, i, 1), &AT(g, un, i, 1),
                       (size_t)g->last * sizeof *u);
        }
    }
    return u;
}
