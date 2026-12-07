#pragma once

#include "lexer.h"

typedef struct Variable Variable;
typedef struct Expression Expression;
typedef struct Statement Statement;
typedef struct Function Function;
typedef struct Program Program;

typedef struct Type Type;
typedef enum {
  TYPE_VOID,
  TYPE_INTEGER,
  TYPE_POINTER,
  TYPE_SLICE,
  TYPE_OPTIONAL,
} TypeKind;
struct Type {
  TypeKind kind;
  size_t size;
  bool is_signed; // INTEGER
  Type* base; // POINTER, SLICE, OPTIONAL
};

struct Variable {
  Variable* next;

  // Set by parser
  char* name;
  Type* type;

  // Set by checker
  int64_t offset;
};

typedef enum {
  EXPRESSION_NULL,
  EXPRESSION_INTEGER,
  EXPRESSION_STRING,
  EXPRESSION_IDENTIFIER,

  EXPRESSION_CAST,
  EXPRESSION_LENGTH,
  EXPRESSION_SYSCALL,

  EXPRESSION_UNWRAP,
  EXPRESSION_DEREFERENCE,
  EXPRESSION_INDEX,
  EXPRESSION_CALL,

  EXPRESSION_NEGATE,
  EXPRESSION_ADDRESS,

  EXPRESSION_ADD,
  EXPRESSION_SUBTRACT,
  EXPRESSION_MULTIPLY,
  EXPRESSION_DIVIDE,
} ExpressionKind;
struct Expression {
  Expression* next;
  ExpressionKind kind;

  // Set by parser
  uint64_t integer; // INTEGER
  char* string; // STRING
  size_t length; // STRING
  char* name; // IDENTIFIER
  Expression* callee; // CALL
  Expression* arguments; // SYSCALL, CALL?
  Expression* operand; // CAST, LENGTH, UNWRAP, DEREFERENCE, INDEX, NEGATE, ADDRESS
  Expression* index; // INDEX
  Expression* left; // ADD, SUBTRACT, MULTIPLY, DIVIDE
  Expression* right; // ADD, SUBTRACT, MULTIPLY, DIVIDE

  // Set by checker
  Type* type; // (Parser: CAST)
  Variable* variable; // IDENTIFIER
  Function* function; // CALL
};

typedef enum {
  STATEMENT_BLOCK,
  STATEMENT_VARIABLE,
  STATEMENT_ASSIGNMENT,
  STATEMENT_RETURN,
  STATEMENT_EXPRESSION,
} StatementKind;
struct Statement {
  Statement* next;
  StatementKind kind;

  // Set by parser
  Statement* statements; // BLOCK?
  Expression* expression; // VARIABLE, ASSIGNMENT, RETURN?, EXPRESSION
  Variable* variable; // VARIABLE
  Expression* target; // ASSIGNMENT
};

struct Function {
  Function* next;

  // Set by parser
  char* name;
  Variable* parameters; // ?
  Type* type;
  Statement* statement;

  // Set by checker
  int64_t stack_size;
  int64_t return_offset;
};

struct Program {
  Function* functions;
};

Program* parse(Token* tokens);
