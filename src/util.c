#include "util.h"

#include <assert.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

noreturn void error(const char* format, ...) {
  va_list arguments;
  va_start(arguments, format);
  if (isatty(fileno(stderr))) {
    fprintf(stderr, "\x1b[1;31merror:\x1b[0m ");
  } else {
    fprintf(stderr, "error: ");
  }
  vfprintf(stderr, format, arguments);
  fprintf(stderr, "\n");
  va_end(arguments);
  exit(1);
}

int64_t align(size_t value, size_t to) {
  return (value + to - 1) / to * to;
}
