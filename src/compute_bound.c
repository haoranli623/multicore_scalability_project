#define _POSIX_C_SOURCE 200809L

#include "csv.h"
#include "timer.h"
#include "util.h"

#include <getopt.h>
#include <omp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct options {
    long size;
    long iters;
    long threads;
    long repeats;
    const char *output_path;
};

struct padded_sum {
    double value;
    char pad[64 - sizeof(double)];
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

    opt->size = 16384;
    opt->iters = 1200;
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
    double *seed = NULL;
    struct padded_sum *thread_sums = NULL;
    int max_threads;
    double runtime_sum = 0.0;
    double serial_overhead = 0.0;
    double checksum = 0.0;
    struct benchmark_result row;

    if (parse_args(argc, argv, &opt) != 0) {
        return 1;
    }

    omp_set_num_threads((int)opt.threads);
    max_threads = omp_get_max_threads();

    {
        /* Setup is intentionally small and reproducible: initialize a cache-resident seed array. */
        double setup_start = timer_now_sec();
        if (posix_memalign((void **)&seed, 64, (size_t)opt.size * sizeof(double)) != 0 ||
            posix_memalign((void **)&thread_sums, 64, (size_t)max_threads * sizeof(struct padded_sum)) != 0) {
            fprintf(stderr, "aligned allocation failed\n");
            free(seed);
            free(thread_sums);
            return 1;
        }

        for (long i = 0; i < opt.size; ++i) {
            seed[i] = 0.5 + (double)(i % 257) * 1e-4;
        }
        for (int t = 0; t < max_threads; ++t) {
            thread_sums[t].value = 0.0;
        }
        serial_overhead += timer_elapsed_sec(setup_start, timer_now_sec());
    }

    for (long rep = 0; rep < opt.repeats; ++rep) {
        double rep_start = timer_now_sec();
        double rep_checksum = 0.0;

#pragma omp parallel
        {
            int tid = omp_get_thread_num();
            int nth = omp_get_num_threads();
            double a0 = 1.0001 + (double)(tid + 1) * 1e-3;
            double a1 = 1.1001 + (double)(tid + 1) * 1e-3;
            double a2 = 1.2001 + (double)(tid + 1) * 1e-3;
            double a3 = 1.3001 + (double)(tid + 1) * 1e-3;
            double a4 = 1.4001 + (double)(tid + 1) * 1e-3;
            double a5 = 1.5001 + (double)(tid + 1) * 1e-3;
            double a6 = 1.6001 + (double)(tid + 1) * 1e-3;
            double a7 = 1.7001 + (double)(tid + 1) * 1e-3;

            /*
             * Compute-focused kernel:
             * - tiny working set (seed array)
             * - many floating-point updates per element
             * - private accumulators per thread
             * - single final write to padded per-thread slot to avoid false sharing
             */
            for (long i = tid; i < opt.size; i += nth) {
                double s = seed[i];
                double x0 = a0 + s * 0.11;
                double x1 = a1 + s * 0.13;
                double x2 = a2 + s * 0.17;
                double x3 = a3 + s * 0.19;
                double x4 = a4 + s * 0.23;
                double x5 = a5 + s * 0.29;
                double x6 = a6 + s * 0.31;
                double x7 = a7 + s * 0.37;

                for (long it = 0; it < opt.iters; ++it) {
                    for (int u = 0; u < 12; ++u) {
                        double t0 = x0 * 0.73 + x1 * 0.27 + s * 1e-6;
                        double t1 = x1 * 0.71 + x2 * 0.29 + s * 2e-6;
                        double t2 = x2 * 0.69 + x3 * 0.31 + s * 3e-6;
                        double t3 = x3 * 0.67 + x4 * 0.33 + s * 4e-6;
                        double t4 = x4 * 0.65 + x5 * 0.35 + s * 5e-6;
                        double t5 = x5 * 0.63 + x6 * 0.37 + s * 6e-6;
                        double t6 = x6 * 0.61 + x7 * 0.39 + s * 7e-6;
                        double t7 = x7 * 0.59 + x0 * 0.41 + s * 8e-6;

                        x0 = t0 * 0.999 + t4 * 0.001;
                        x1 = t1 * 0.999 + t5 * 0.001;
                        x2 = t2 * 0.999 + t6 * 0.001;
                        x3 = t3 * 0.999 + t7 * 0.001;
                        x4 = t4 * 0.999 + t0 * 0.001;
                        x5 = t5 * 0.999 + t1 * 0.001;
                        x6 = t6 * 0.999 + t2 * 0.001;
                        x7 = t7 * 0.999 + t3 * 0.001;
                    }
                }

                a0 += x0 * 1e-3;
                a1 += x1 * 1e-3;
                a2 += x2 * 1e-3;
                a3 += x3 * 1e-3;
                a4 += x4 * 1e-3;
                a5 += x5 * 1e-3;
                a6 += x6 * 1e-3;
                a7 += x7 * 1e-3;
            }

            thread_sums[tid].value = a0 + a1 + a2 + a3 + a4 + a5 + a6 + a7;
        }

        for (int t = 0; t < max_threads; ++t) {
            rep_checksum += thread_sums[t].value;
        }

        runtime_sum += timer_elapsed_sec(rep_start, timer_now_sec());
        checksum += rep_checksum;
    }

    {
        /* Small deterministic serial tail for T_serial bookkeeping. */
        double tail_start = timer_now_sec();
        long sample = opt.size < 64 ? opt.size : 64;
        for (long i = 0; i < sample; ++i) {
            checksum += seed[i] * 1e-9;
        }
        serial_overhead += timer_elapsed_sec(tail_start, timer_now_sec());
    }

    row.benchmark = "compute_bound";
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
            free(seed);
            free(thread_sums);
            return 1;
        }
    }

    free(seed);
    free(thread_sums);
    return 0;
}
