#pragma once

#include <stdnoreturn.h>

#define countof(array) (sizeof(array) / sizeof(*array))

__attribute__((format(printf, 1, 2)))
noreturn void error(const char* format, ...);
