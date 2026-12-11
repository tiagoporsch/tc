#include "lexer.h"

#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "util.h"

static struct { char** items; size_t count, capacity; } file_paths;

static Token token_new(TokenKind kind, Location location, const char* end) {
  size_t length = end - location.position;
  Token token = { .kind = kind, .text = calloc(length + 1, 1), .location = location };
  memcpy(token.text, location.position, length);
  return token;
}

TokenList tokenize(const char* path) {
  char* real_path = realpath(path, nullptr);
  if (real_path == nullptr)
    error("could not open file '%s'", path);
  append(&file_paths, real_path);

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

  TokenList tokens = {};
  char* cursor = contents;
  Location location = { .path = path, .source = contents };
  while (*cursor != '\0') {
    location.position = cursor;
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
      size_t length = cursor - start;

      TokenKind kind = TOKEN_IDENTIFIER;
      static char* keywords[] = {
        "break", "continue", "else", "false", "fn", "if", "import", "null", "return",
        "true", "var", "while",
      };
      for (size_t i = 0; i < countof(keywords); i++) {
        if (strlen(keywords[i]) == length && !strncmp(keywords[i], start, length)) {
          kind = TOKEN_KEYWORD;
          break;
        }
      }

      append(&tokens, token_new(kind, location, cursor));
    } else if (*cursor == '"') {
      cursor++;
      char* string = malloc(strlen(cursor) + 1);
      size_t length = 0;
      while (*cursor != '"') {
        if (*cursor == '\0' || *cursor == '\n') {
          error_at(location, "unterminated string literal");
        }
        char c = *cursor++;
        if (c == '\\') {
          switch (*cursor++) {
          case 'n': c = '\n'; break;
          case 't': c = '\t'; break;
          case '0': c = '\0'; break;
          case '\\': c = '\\'; break;
          case '"': c = '"'; break;
          default: error_at((Location) { path, contents, cursor - 2 }, "invalid escape sequence");
          }
        }
        string[length++] = c;
      }
      cursor++;

      Token token = token_new(TOKEN_STRING, location, cursor);
      token.string = string;
      token.length = length;
      append(&tokens, token);
    } else if (ispunct(*cursor)) {
      char* start = cursor;
      cursor++;
      static char* punctuations[] = { "==", "!=", "<=", ">=" };
      for (size_t i = 0; i < countof(punctuations); i++) {
        if (!strncmp(punctuations[i], start, 2)) {
          cursor++;
          break;
        }
      }
      append(&tokens, token_new(TOKEN_PUNCTUATION, location, cursor));
    } else if (isdigit(*cursor)) {
      char* start = cursor;
      errno = 0;
      int64_t value = strtoll(cursor, &cursor, 10);
      if (cursor == start)
        error_at(location, "invalid integer constant");
      if (errno == ERANGE)
        error_at(location, "integer literal is too large");

      Token token = token_new(TOKEN_INTEGER, location, cursor);
      token.integer = value;
      append(&tokens, token);
    } else {
      error_at(location, "unexpected character");
    }
  }
  location.position = cursor;
  append(&tokens, token_new(TOKEN_EOF, location, cursor));

  for (size_t i = 0; tokens.items[i].kind != TOKEN_EOF;) {
    Token* token = &tokens.items[i];
    if (strcmp(token[0].text, "import") != 0) {
      i++;
      continue;
    }

    if (token[1].kind != TOKEN_STRING)
      error_at(token[1].location, "expected a string");
    token[1].string[token[1].length] = '\0';

    if (strcmp(token[2].text, ";") != 0)
      error_at(token[2].location, "expected ;");

    char* import_path = realpath(token[1].string, nullptr);
    if (import_path == nullptr)
      error_at(token[1].location, "could not open file");

    bool found = false;
    for (size_t j = 0; j < file_paths.count; j++)
      found = found || !strcmp(file_paths.items[j], import_path);

    memmove(token, token + 3, (tokens.count - i - 3) * sizeof(Token));
    tokens.count -= 3;
    if (!found) {
      TokenList imported = tokenize(import_path);
      tokens.count--;
      for (size_t j = 0; j < imported.count; j++)
        append(&tokens, imported.items[j]);
    }
  }

  return tokens;
}
