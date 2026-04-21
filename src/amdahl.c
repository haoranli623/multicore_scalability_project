#include "amdahl.h"

double clamp_fraction(double value) {
    if (value < 0.0) {
        return 0.0;
    }
    if (value > 1.0) {
        return 1.0;
    }
    return value;
}

double predicted_speedup(double parallel_fraction_f, int cores_p) {
    double f = clamp_fraction(parallel_fraction_f);
    int p = cores_p;
    if (p < 1) {
        p = 1;
    }
    /* Amdahl's law: S(p) = 1 / ((1 - F) + F/p). */
    return 1.0 / ((1.0 - f) + f / (double)p);
}

double compute_parallel_fraction(double t1_total_sec, double t_serial_sec) {
    if (t1_total_sec <= 0.0) {
        return 0.0;
    }
    return clamp_fraction((t1_total_sec - t_serial_sec) / t1_total_sec);
}
