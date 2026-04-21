#ifndef UTIL_H
#define UTIL_H

#include <stdio.h>

int util_parse_positive_long(const char *text, const char *name, long *out);
int util_parse_nonnegative_long(const char *text, const char *name, long *out);
void util_print_common_options(FILE *stream, int include_sync_options);

#endif
