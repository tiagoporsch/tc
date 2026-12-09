#pragma once

#include <stddef.h>
#include <stdint.h>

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

  uint64_t integer; // INTEGER
  char* string; // STRING
  size_t length; // STRING
};

TokenList tokenize(const char* path);
