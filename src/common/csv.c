#include "csv.h"

#include <errno.h>
#include <string.h>
#include <sys/stat.h>

static int file_exists(const char *path) {
    struct stat st;
    return stat(path, &st) == 0;
}

void csv_print_header(FILE *stream) {
    fprintf(stream,
            "benchmark,mode,size,iters,repeats,threads,sync_frequency,"
            "runtime_sec,total_runtime_sec,serial_overhead_sec,checksum\n");
}

void csv_print_row(FILE *stream, const struct benchmark_result *row) {
    fprintf(stream,
            "%s,%s,%ld,%ld,%ld,%ld,%ld,%.9f,%.9f,%.9f,%.12e\n",
            row->benchmark,
            row->mode,
            row->size,
            row->iters,
            row->repeats,
            row->threads,
            row->sync_frequency,
            row->runtime_sec,
            row->total_runtime_sec,
            row->serial_overhead_sec,
            row->checksum);
}

int csv_append_row(const char *path, const struct benchmark_result *row) {
    int exists = file_exists(path);
    FILE *fp = fopen(path, exists ? "a" : "w");
    if (fp == NULL) {
        fprintf(stderr, "failed to open CSV output file '%s': %s\n", path, strerror(errno));
        return -1;
    }

    if (!exists) {
        csv_print_header(fp);
    }
    csv_print_row(fp, row);

    if (fclose(fp) != 0) {
        fprintf(stderr, "failed to close CSV output file '%s': %s\n", path, strerror(errno));
        return -1;
    }
    return 0;
}
