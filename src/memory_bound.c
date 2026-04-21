#define _POSIX_C_SOURCE 200809L

#include "csv.h"
#include "timer.h"
#include "util.h"

#include <getopt.h>
#include <omp.h>
#include <stdio.h>
#include <stdlib.h>

struct options {
    long size;
    long iters;
    long threads;
    long repeats;
    const char *output_path;
};

static void print_usage(const char *prog) {
    fprintf(stderr, "Usage: %s [options]\n", prog);
    util_print_common_options(stderr, 0);
}

static int parse_args(int argc, char **argv, struct options *opt) {
    int c;
    int option_index = 0;
    static struct option long_options[] = {
        {"size", required_argument, 0, 's'},
        {"iters", required_argument, 0, 'i'},
        {"threads", required_argument, 0, 't'},
        {"repeats", required_argument, 0, 'r'},
        {"output", required_argument, 0, 'o'},
        {"help", no_argument, 0, 'h'},
        {0, 0, 0, 0}
    };

    opt->size = 4000000;
    opt->iters = 20;
    opt->threads = 1;
    opt->repeats = 3;
    opt->output_path = NULL;

    while ((c = getopt_long(argc, argv, "", long_options, &option_index)) != -1) {
        switch (c) {
        case 's':
            if (util_parse_positive_long(optarg, "--size", &opt->size) != 0) {
                return -1;
            }
            break;
        case 'i':
            if (util_parse_positive_long(optarg, "--iters", &opt->iters) != 0) {
                return -1;
            }
            break;
        case 't':
            if (util_parse_positive_long(optarg, "--threads", &opt->threads) != 0) {
                return -1;
            }
            break;
        case 'r':
            if (util_parse_positive_long(optarg, "--repeats", &opt->repeats) != 0) {
                return -1;
            }
            break;
        case 'o':
            opt->output_path = optarg;
            break;
        case 'h':
            print_usage(argv[0]);
            exit(0);
        default:
            print_usage(argv[0]);
            return -1;
        }
    }

    return 0;
}

int main(int argc, char **argv) {
    struct options opt;
    double *a = NULL;
    double *b = NULL;
    double *c = NULL;
    const double alpha = 1.001;
    const double beta = 0.999;
    const double gamma = 0.0001;
    double serial_overhead = 0.0;
    double runtime_sum = 0.0;
    double checksum = 0.0;
    struct benchmark_result row;

    if (parse_args(argc, argv, &opt) != 0) {
        return 1;
    }

    omp_set_num_threads((int)opt.threads);

    {
        /* Serial allocation and initialization form T_serial for Amdahl F. */
        double setup_start = timer_now_sec();
        if (posix_memalign((void **)&a, 64, (size_t)opt.size * sizeof(double)) != 0 ||
            posix_memalign((void **)&b, 64, (size_t)opt.size * sizeof(double)) != 0 ||
            posix_memalign((void **)&c, 64, (size_t)opt.size * sizeof(double)) != 0) {
            fprintf(stderr, "aligned allocation failed\n");
            free(a);
            free(b);
            free(c);
            return 1;
        }

        for (long i = 0; i < opt.size; ++i) {
            a[i] = 0.0;
            b[i] = 1.0 + (double)(i % 127) * 1e-4;
            c[i] = 2.0 + (double)(i % 257) * 1e-4;
        }
        serial_overhead += timer_elapsed_sec(setup_start, timer_now_sec());
    }

    for (long rep = 0; rep < opt.repeats; ++rep) {
        double rep_start = timer_now_sec();
        double rep_checksum = 0.0;

        for (long it = 0; it < opt.iters; ++it) {
            /* Streaming updates over large arrays to stress memory bandwidth. */
#pragma omp parallel for schedule(static) reduction(+ : rep_checksum)
            for (long i = 0; i < opt.size; ++i) {
                a[i] = b[i] + alpha * c[i];
                b[i] = a[i] - beta * b[i];
                c[i] = c[i] + gamma;
                rep_checksum += a[i] + 0.5 * b[i] + 0.25 * c[i];
            }
        }

        runtime_sum += timer_elapsed_sec(rep_start, timer_now_sec());
        checksum += rep_checksum;
    }

    {
        /* Serial tail section keeps a reproducible non-parallel component. */
        double tail_start = timer_now_sec();
        long sample = opt.size < 64 ? opt.size : 64;
        for (long i = 0; i < sample; ++i) {
            checksum += a[i] * 1e-9;
        }
        serial_overhead += timer_elapsed_sec(tail_start, timer_now_sec());
    }

    row.benchmark = "memory_bound";
    row.mode = "none";
    row.size = opt.size;
    row.iters = opt.iters;
    row.repeats = opt.repeats;
    row.threads = opt.threads;
    row.sync_frequency = 0;
    row.runtime_sec = runtime_sum / (double)opt.repeats;
    row.total_runtime_sec = row.runtime_sec + serial_overhead;
    row.serial_overhead_sec = serial_overhead;
    row.checksum = checksum;

    csv_print_header(stdout);
    csv_print_row(stdout, &row);

    if (opt.output_path != NULL) {
        if (csv_append_row(opt.output_path, &row) != 0) {
            free(a);
            free(b);
            free(c);
            return 1;
        }
    }

    free(a);
    free(b);
    free(c);
    return 0;
}
