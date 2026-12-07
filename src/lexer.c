#include "lexer.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "util.h"

static Token* new_token(TokenKind kind, char* start, char* end) {
  Token* token = calloc(1, sizeof(Token));
  token->kind = kind;
  token->text = calloc(end - start + 1, 1);
  memcpy(token->text, start, end - start);
  return token;
}

Token* tokenize(const char* path) {
  FILE* file = fopen(path, "r");
  if (file == nullptr)
    error("could not open file '%s'", path);
  fseek(file, 0, SEEK_END);
  size_t length = ftell(file);
  fseek(file, 0, SEEK_SET);
  char* contents = malloc(length + 1);
  fread(contents, 1, length, file);
  fclose(file);
  contents[length] = '\0';

  Token head = {}, *tail = &head;
  char* cursor = contents;
  while (*cursor != '\0') {
    if (isspace(*cursor)) {
      cursor++;
    } else if (cursor[0] == '/' && cursor[1] == '/') {
      while (*cursor != '\0' && *cursor != '\n') {
        cursor++;
      }
    } else if (isalpha(*cursor) || *cursor == '_') {
      char* start = cursor;
      while (isalnum(*cursor) || *cursor == '_') {
        cursor++;
      }

      TokenKind kind = TOKEN_IDENTIFIER;
      static char* keywords[] = { "fn", "import", "null", "return", "var" };
      for (size_t i = 0; i < countof(keywords); i++) {
        if (strlen(keywords[i]) == (size_t) (cursor - start) && !strncmp(keywords[i], start, cursor - start)) {
          kind = TOKEN_KEYWORD;
          break;
        }
      }

      tail = tail->next = new_token(kind, start, cursor);
    } else if (*cursor == '"') {
      char* start = cursor++;
      char* string = malloc(strlen(cursor) + 1);
      size_t length = 0;
      while (*cursor != '"') {
        if (*cursor == '\0' || *cursor == '\n') {
          error("unterminated string literal");
        }
        char c = *cursor++;
        if (c == '\\') {
          switch (*cursor++) {
          case 'n': c = '\n'; break;
          case 't': c = '\t'; break;
          case '0': c = '\0'; break;
          case '\\': c = '\\'; break;
          case '"': c = '"'; break;
          default: error("invalid escape sequence");
          }
        }
        string[length++] = c;
      }
      cursor++;

      tail = tail->next = new_token(TOKEN_STRING, start, cursor);
      tail->string = string;
      tail->length = length;
    } else if (ispunct(*cursor)) {
      char* start = cursor;
      cursor++;
      tail = tail->next = new_token(TOKEN_PUNCTUATION, start, cursor);
    } else if (isdigit(*cursor)) {
      char* start = cursor;
      uint64_t value = strtoull(cursor, &cursor, 10);
      if (cursor == start)
        error("invalid integer constant");

      tail = tail->next = new_token(TOKEN_INTEGER, start, cursor);
      tail->integer = value;
    } else {
      error("invalid token");
    }
  }
  tail->next = new_token(TOKEN_EOF, cursor, cursor);

  Token* token = &head;
  while (token->next->kind != TOKEN_EOF) {
    if (strcmp(token->next->text, "import") != 0) {
      token = token->next;
      continue;
    }
    if (token->next->next->kind != TOKEN_STRING) {
      error("expected a string");
    }
    for (size_t i = 0; i < token->next->next->length; i++) {
      if (token->next->next->string[i] == '\0') {
        error("zero byte in import string");
      }
    }
    token->next->next->string[token->next->next->length] = '\0';
    if (strcmp(token->next->next->next->text, ";") != 0) {
      error("expected a ';'");
    }
    tail->next = tokenize(token->next->next->string);
    while (tail->next->kind != TOKEN_EOF) {
      tail = tail->next;
    }
    token->next = token->next->next->next->next;
  }

  return head.next;
}
