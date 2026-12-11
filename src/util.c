#include "util.h"

#include <assert.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static void verror(const char* format, va_list arguments) {
  if (isatty(fileno(stderr)))
    fprintf(stderr, "\x1b[1;31merror:\x1b[0m ");
  else
    fprintf(stderr, "error: ");
  vfprintf(stderr, format, arguments);
  fprintf(stderr, "\n");
}

noreturn void error(const char* format, ...) {
  va_list arguments;
  va_start(arguments, format);
  verror(format, arguments);
  va_end(arguments);
  exit(1);
}

// Prints, for example:
//   file.t:4:   var s: []u8 = "\q";
//                             ^ invalid escape sequence
noreturn void error_at(Location location, const char* format, ...) {
  const char* line_start = location.position;
  while (line_start > location.source && line_start[-1] != '\n')
    line_start--;
  int line_length = strcspn(line_start, "\n");
  int line = 1;
  for (const char* c = location.source; c < line_start; c++)
    line += *c == '\n';

  int prefix_length = fprintf(stderr, "%s:%d: ", location.path, line);
  fprintf(stderr, "%.*s\n", line_length, line_start);
  fprintf(stderr, "%*s", prefix_length, "");
  for (const char* c = line_start; c < location.position; c++)
    fputc(*c == '\t' ? '\t' : ' ', stderr);
  fprintf(stderr, "^ ");

  va_list arguments;
  va_start(arguments, format);
  vfprintf(stderr, format, arguments);
  va_end(arguments);
  fprintf(stderr, "\n");
  exit(1);
}

int64_t align(size_t value, size_t to) {
  return (value + to - 1) / to * to;
}
