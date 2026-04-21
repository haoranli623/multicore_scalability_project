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
    long sync_frequency;
    const char *mode;
    const char *output_path;
};

static void print_usage(const char *prog) {
    fprintf(stderr, "Usage: %s [options]\n", prog);
    util_print_common_options(stderr, 1);
}

static int parse_args(int argc, char **argv, struct options *opt) {
    int c;
    int option_index = 0;
    static struct option long_options[] = {
        {"size", required_argument, 0, 's'},
        {"iters", required_argument, 0, 'i'},
        {"threads", required_argument, 0, 't'},
        {"repeats", required_argument, 0, 'r'},
        {"mode", required_argument, 0, 'm'},
        {"sync-frequency", required_argument, 0, 'f'},
        {"output", required_argument, 0, 'o'},
        {"help", no_argument, 0, 'h'},
        {0, 0, 0, 0}
    };

    opt->size = 100000;
    opt->iters = 20;
    opt->threads = 1;
    opt->repeats = 3;
    opt->sync_frequency = 10;
    opt->mode = "atomic";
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
        case 'm':
            opt->mode = optarg;
            break;
        case 'f':
            if (util_parse_positive_long(optarg, "--sync-frequency", &opt->sync_frequency) != 0) {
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

    if (strcmp(opt->mode, "atomic") != 0 && strcmp(opt->mode, "barrier") != 0) {
        fprintf(stderr, "invalid --mode '%s' (expected atomic|barrier)\n", opt->mode);
        return -1;
    }

    return 0;
}

static void run_atomic(const struct options *opt, double *runtime_sum, double *checksum) {
    long long shared_counter = 0;

    for (long rep = 0; rep < opt->repeats; ++rep) {
        double rep_start = timer_now_sec();
        double rep_checksum = 0.0;

        /* Frequent atomics intentionally create synchronization contention. */
#pragma omp parallel reduction(+ : rep_checksum) shared(shared_counter)
        {
            int tid = omp_get_thread_num();
            double local = (double)(tid + 1);

            for (long it = 0; it < opt->iters; ++it) {
                for (long i = 0; i < opt->size; ++i) {
                    local = local * 1.0000003 + 0.0000007;
                    if ((i % opt->sync_frequency) == 0) {
#pragma omp atomic update
                        shared_counter += 1;
                    }
                }
            }

            rep_checksum += local;
        }

        *runtime_sum += timer_elapsed_sec(rep_start, timer_now_sec());
        *checksum += rep_checksum + (double)shared_counter * 1e-12;
    }
}

static void run_barrier(const struct options *opt, double *runtime_sum, double *checksum) {
    for (long rep = 0; rep < opt->repeats; ++rep) {
        double rep_start = timer_now_sec();
        double rep_checksum = 0.0;

        /* Frequent barriers with tiny work chunks emphasize barrier overhead. */
#pragma omp parallel reduction(+ : rep_checksum)
        {
            int tid = omp_get_thread_num();
            double local = (double)(tid + 1);

            for (long it = 0; it < opt->iters; ++it) {
                long full_segments = opt->size / opt->sync_frequency;
                long remainder = opt->size % opt->sync_frequency;

                for (long seg = 0; seg < full_segments; ++seg) {
                    for (long w = 0; w < opt->sync_frequency; ++w) {
                        local = local * 1.0000001 + 0.0000003;
                    }
#pragma omp barrier
                }

                if (remainder > 0) {
                    for (long w = 0; w < remainder; ++w) {
                        local = local * 1.0000001 + 0.0000003;
                    }
#pragma omp barrier
                }
            }

            rep_checksum += local;
        }

        *runtime_sum += timer_elapsed_sec(rep_start, timer_now_sec());
        *checksum += rep_checksum;
    }
}

int main(int argc, char **argv) {
    struct options opt;
    double serial_overhead = 0.0;
    double runtime_sum = 0.0;
    double checksum = 0.0;
    struct benchmark_result row;

    if (parse_args(argc, argv, &opt) != 0) {
        return 1;
    }

    omp_set_num_threads((int)opt.threads);

    {
        /* Serial setup contributes to T_serial for reproducible F computation. */
        double setup_start = timer_now_sec();
        volatile long serial_seed = 0;
        for (long i = 0; i < opt.sync_frequency * 4; ++i) {
            serial_seed += (i % 3);
        }
        checksum += (double)serial_seed * 1e-12;
        serial_overhead += timer_elapsed_sec(setup_start, timer_now_sec());
    }

    if (strcmp(opt.mode, "atomic") == 0) {
        run_atomic(&opt, &runtime_sum, &checksum);
    } else {
        run_barrier(&opt, &runtime_sum, &checksum);
    }

    {
        double tail_start = timer_now_sec();
        checksum += 1e-9;
        serial_overhead += timer_elapsed_sec(tail_start, timer_now_sec());
    }

    row.benchmark = "sync_heavy";
    row.mode = opt.mode;
    row.size = opt.size;
    row.iters = opt.iters;
    row.repeats = opt.repeats;
    row.threads = opt.threads;
    row.sync_frequency = opt.sync_frequency;
    row.runtime_sec = runtime_sum / (double)opt.repeats;
    row.total_runtime_sec = row.runtime_sec + serial_overhead;
    row.serial_overhead_sec = serial_overhead;
    row.checksum = checksum;

    csv_print_header(stdout);
    csv_print_row(stdout, &row);

    if (opt.output_path != NULL) {
        if (csv_append_row(opt.output_path, &row) != 0) {
            return 1;
        }
    }

    return 0;
}
