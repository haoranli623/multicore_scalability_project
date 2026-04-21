#ifndef AMDAHL_H
#define AMDAHL_H

double clamp_fraction(double value);
double predicted_speedup(double parallel_fraction_f, int cores_p);
double compute_parallel_fraction(double t1_total_sec, double t_serial_sec);

#endif
