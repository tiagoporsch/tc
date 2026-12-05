#pragma once

#include "lexer.h"

typedef struct Literal Literal;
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

typedef struct Type Type;
typedef enum {
  TYPE_I64,
} TypeKind;
struct Type {
  TypeKind kind;
};

struct Variable {
  Variable* next;
  char* name;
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
  EXPRESSION_SUBTRACT,
  EXPRESSION_MULTIPLY,
  EXPRESSION_DIVIDE,
} ExpressionKind;
struct Expression {
  Expression* next;
  ExpressionKind kind;

  Literal* literal; // LITERAL
  char* name; // VARIABLE, CALL
  Expression* arguments; // CALL?
  Expression* operand; // NEGATE
  Expression* left; // ADD, SUBTRACT, MULTIPLY, DIVIDE
  Expression* right; // ADD, SUBTRACT, MULTIPLY, DIVIDE

  // Checker
  Type* type;
  Variable* variable; // VARIABLE
  Function* function; // CALL
};

typedef enum {
  STATEMENT_BLOCK,
  STATEMENT_RETURN,
  STATEMENT_VARIABLE,
  STATEMENT_ASSIGNMENT,
  STATEMENT_EXPRESSION,
} StatementKind;
struct Statement {
  Statement* next;
  StatementKind kind;

  Statement* statements; // BLOCK?
  Expression* expression; // RETURN?, VARIABLE, ASSIGNMENT, EXPRESSION
  Variable* variable; // VARIABLE
  Expression* target; // ASSIGNMENT
};

struct Function {
  Function* next;
  char* name;
  Variable* parameters; // ?
  Type* type; // ?
  Statement* statement;

  // Checker
  int64_t stack_size;
};

struct Program {
  Function* functions;
};

Program* parse(Token* tokens);
