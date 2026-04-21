#include "util.h"

#include <errno.h>
#include <limits.h>
#include <stdlib.h>

static int parse_long_core(const char *text, long *out) {
    char *end = NULL;
    long value;

    errno = 0;
    value = strtol(text, &end, 10);
    if (errno != 0 || end == text || *end != '\0') {
        return -1;
    }
    if (value == LONG_MIN || value == LONG_MAX) {
        return -1;
    }
    *out = value;
    return 0;
}

int util_parse_positive_long(const char *text, const char *name, long *out) {
    long value;
    if (parse_long_core(text, &value) != 0 || value <= 0) {
        fprintf(stderr, "invalid value for %s: '%s' (must be > 0)\n", name, text);
        return -1;
    }
    *out = value;
    return 0;
}

int util_parse_nonnegative_long(const char *text, const char *name, long *out) {
    long value;
    if (parse_long_core(text, &value) != 0 || value < 0) {
        fprintf(stderr, "invalid value for %s: '%s' (must be >= 0)\n", name, text);
        return -1;
    }
    *out = value;
    return 0;
}

void util_print_common_options(FILE *stream, int include_sync_options) {
    fprintf(stream, "  --size N            Problem size\n");
    fprintf(stream, "  --iters N           Iterations inside kernel\n");
    fprintf(stream, "  --threads N         Number of OpenMP threads\n");
    fprintf(stream, "  --repeats N         Number of timing repeats\n");
    if (include_sync_options) {
        fprintf(stream, "  --mode atomic|barrier\n");
        fprintf(stream, "  --sync-frequency N  Work units between synchronization points\n");
    }
    fprintf(stream, "  --output PATH       Optional CSV file to append the row\n");
    fprintf(stream, "  --help              Show this help message\n");
}
