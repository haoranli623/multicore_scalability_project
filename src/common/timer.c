#define _POSIX_C_SOURCE 200809L

#include "timer.h"

#include <time.h>

double timer_now_sec(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec * 1e-9;
}

double timer_elapsed_sec(double start_sec, double end_sec) {
    return end_sec - start_sec;
}
