#pragma once

#define _POSIX_C_SOURCE 200809L

#include <stddef.h>
#include <stdint.h>
#include <stdnoreturn.h>

#define countof(array) (sizeof(array) / sizeof(*array))

__attribute__((format(printf, 1, 2)))
noreturn void error(const char* format, ...);

int64_t align(size_t value, size_t to);
