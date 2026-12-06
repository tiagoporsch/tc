#include "util.h"

#include <assert.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#define RED "\x1b[1;31m"
#define RESET "\x1b[0m"

noreturn void error(const char* format, ...) {
	va_list args;
	va_start(args, format);
	if (isatty(fileno(stderr))) {
		fprintf(stderr, RED "error:" RESET " ");
	} else {
		fprintf(stderr, "error: ");
	}
	vfprintf(stderr, format, args);
	fprintf(stderr, "\n");
	va_end(args);
	exit(1);
}

int64_t align(size_t value, size_t to) {
	return (value + to - 1) / to * to;
}
