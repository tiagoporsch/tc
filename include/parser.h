#pragma once

#include "lexer.h"

typedef struct Literal Literal;
typedef enum {
  LITERAL_INTEGER,
} LiteralKind;
struct Literal {
  LiteralKind kind;

  uint64_t integer; // INTEGER
};

typedef struct Identifier Identifier;
struct Identifier {
  char* text;
  size_t length;
};

typedef struct Type Type;
typedef enum {
  TYPE_I64,
} TypeKind;
struct Type {
  TypeKind kind;
};

typedef struct Expression Expression;
typedef enum {
  EXPRESSION_LITERAL,
} ExpressionKind;
struct Expression {
  ExpressionKind kind;

  Literal* literal; // LITERAL
};

typedef struct Statement Statement;
typedef enum {
  STATEMENT_BLOCK,
  STATEMENT_RETURN,
} StatementKind;
struct Statement {
  Statement* next;
  StatementKind kind;

  Statement* statements; // BLOCK
  Expression* expression; // RETURN?
};

typedef struct Function Function;
struct Function {
  Function* next;
  Identifier* name;
  Type* type;
  Statement* statement;
};

typedef struct Program Program;
struct Program {
  Function* functions;
};

Program* parse(Token* tokens);
