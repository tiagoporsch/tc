#pragma once

#define _POSIX_C_SOURCE 200809L

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <stdnoreturn.h>

#define min(a, b) ((a) < (b) ? (a) : (b))

#define countof(array) (sizeof(array) / sizeof(*array))

#define append(array, item) do { \
  if ((array)->count == (array)->capacity) { \
    (array)->capacity = (array)->capacity ? (array)->capacity * 2 : 4; \
    (array)->items = realloc((array)->items, (array)->capacity * sizeof(*(array)->items)); \
  } \
  (array)->items[(array)->count++] = (item); \
} while (0)

typedef struct {
  const char* path;
  const char* source;
  const char* position;
} Location;

__attribute__((format(printf, 1, 2)))
noreturn void error(const char* format, ...);

__attribute__((format(printf, 2, 3)))
noreturn void error_at(Location location, const char* format, ...);

int64_t align(size_t value, size_t to);
