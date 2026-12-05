#pragma once

#include "lexer.h"

typedef struct Literal Literal;
typedef struct Identifier Identifier;
typedef struct Variable Variable;
typedef struct Expression Expression;
typedef struct Statement Statement;
typedef struct Function Function;
typedef struct Program Program;

typedef enum {
  LITERAL_INTEGER,
} LiteralKind;
struct Literal {
  LiteralKind kind;

  uint64_t integer; // INTEGER
};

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

struct Variable {
  Variable* next;
  Identifier* name;
  Type* type;

  // Checker
  int64_t offset;
};

typedef enum {
  EXPRESSION_LITERAL,
  EXPRESSION_VARIABLE,
  EXPRESSION_CALL,

  EXPRESSION_NEGATE,

  EXPRESSION_ADD,
} ExpressionKind;
struct Expression {
  Expression* next;
  ExpressionKind kind;

  Literal* literal; // LITERAL
  Identifier* name; // VARIABLE, CALL
  Expression* arguments; // CALL?
  Expression* operand; // NEGATE
  Expression* left; // ADD
  Expression* right; // ADD

  // Checker
  Type* type;
  Variable* variable; // VARIABLE
  Function* function; // CALL
};

typedef enum {
  STATEMENT_BLOCK,
  STATEMENT_RETURN,
} StatementKind;
struct Statement {
  Statement* next;
  StatementKind kind;

  Statement* statements; // BLOCK?
  Expression* expression; // RETURN?
};

struct Function {
  Function* next;
  Identifier* name;
  Variable* parameters; // ?
  Type* type; // ?
  Statement* statement;
};

struct Program {
  Function* functions;
};

Program* parse(Token* tokens);
