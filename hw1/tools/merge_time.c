#include <omp.h>
#include <omp-tools.h>
#include <stdio.h>

static _Thread_local double started;
static _Thread_local unsigned long events;
static _Thread_local double elapsed;

static void measure_reduction(ompt_sync_region_t kind, ompt_scope_endpoint_t endpoint,
                              ompt_data_t *parallel_data, ompt_data_t *task_data,
                              const void *codeptr)
{
    (void)kind;
    (void)parallel_data;
    (void)task_data;
    (void)codeptr;
    if (endpoint == ompt_scope_begin)
        started = omp_get_wtime();
    else if (endpoint == ompt_scope_end) {
        elapsed += omp_get_wtime() - started;
        events++;
    }
}

static void write_thread_sample(ompt_data_t *thread_data)
{
    (void)thread_data;
    if (events)
        fprintf(stderr, "REDUCTION %lu %.6f\n", events, elapsed * 1e6);
}

static int initialize(ompt_function_lookup_t lookup, int device, ompt_data_t *tool_data)
{
    (void)device;
    (void)tool_data;
    ompt_set_callback_t set_callback = (ompt_set_callback_t)lookup("ompt_set_callback");
    if (set_callback(ompt_callback_reduction, (ompt_callback_t)measure_reduction) < ompt_set_sometimes)
        return 0;
    set_callback(ompt_callback_thread_end, (ompt_callback_t)write_thread_sample);
    return 1;
}

ompt_start_tool_result_t *ompt_start_tool(unsigned int omp_version, const char *runtime)
{
    (void)omp_version;
    (void)runtime;
    static ompt_start_tool_result_t tool = {initialize, NULL, {0}};
    return &tool;
}
