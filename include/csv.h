#ifndef CSV_H
#define CSV_H

#include <stdio.h>

struct benchmark_result {
    const char *benchmark;
    const char *mode;
    long size;
    long iters;
    long repeats;
    long threads;
    long sync_frequency;
    double runtime_sec;
    double total_runtime_sec;
    double serial_overhead_sec;
    double checksum;
};

void csv_print_header(FILE *stream);
void csv_print_row(FILE *stream, const struct benchmark_result *row);
int csv_append_row(const char *path, const struct benchmark_result *row);

#endif
