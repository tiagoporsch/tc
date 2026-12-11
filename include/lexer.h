#pragma once

#define _XOPEN_SOURCE 700

#include <stddef.h>
#include <stdint.h>

#include "util.h"

typedef struct Token Token;

typedef struct { Token* items; size_t count, capacity; } TokenList;

typedef enum {
  TOKEN_KEYWORD,
  TOKEN_PUNCTUATION,
  TOKEN_IDENTIFIER,
  TOKEN_INTEGER,
  TOKEN_STRING,
  TOKEN_EOF,
} TokenKind;
struct Token {
  TokenKind kind;
  char* text;
  Location location;

  int64_t integer; // INTEGER
  char* string; // STRING
  size_t length; // STRING
};

TokenList tokenize(const char* path);
