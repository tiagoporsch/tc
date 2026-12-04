#pragma once

#include <stddef.h>
#include <stdint.h>

typedef struct Token Token;
typedef enum {
  TOKEN_KEYWORD,
  TOKEN_PUNCTUATION,
  TOKEN_IDENTIFIER,
  TOKEN_INTEGER,
	TOKEN_EOF,
} TokenKind;
struct Token {
	Token* next;
	TokenKind kind;
	char* text;
	size_t length;

	uint64_t integer; // INTEGER
};

Token* tokenize(const char* path);
