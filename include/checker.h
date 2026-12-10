#pragma once

#include "parser.h"

typedef struct Type Type;
typedef struct Variable Variable;
typedef struct Expression Expression;
typedef struct Statement Statement;
typedef struct Function Function;
typedef struct Program Program;

typedef struct { Type** items; size_t count, capacity; } TypeList;
typedef struct { Variable** items; size_t count, capacity; } VariableList;
typedef struct { Expression** items; size_t count, capacity; } ExpressionList;
typedef struct { Statement** items; size_t count, capacity; } StatementList;
typedef struct { Function** items; size_t count, capacity; } FunctionList;

typedef enum {
  TYPE_VOID,
  TYPE_BOOL,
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
  SyntaxVariable* syntax;
  Type* type;
  int64_t offset; // Set by generator
};

typedef enum {
  // Primary expressions
  EXPRESSION_NULL,
  EXPRESSION_INTEGER,
  EXPRESSION_STRING,
  EXPRESSION_VARIABLE,

  // Built-in expressions
  EXPRESSION_CONVERT,
  EXPRESSION_WRAP,
  EXPRESSION_TAG,
  EXPRESSION_LENGTH,
  EXPRESSION_SYSCALL,
  EXPRESSION_SLICE,

  // Unary postfix expressions
  EXPRESSION_UNWRAP,
  EXPRESSION_TRY,
  EXPRESSION_DEREFERENCE,
  EXPRESSION_INDEX,
  EXPRESSION_CALL,

  // Unary prefix expressions
  EXPRESSION_NEGATE,
  EXPRESSION_ADDRESS,

  // Binary expressions
  EXPRESSION_ADD,
  EXPRESSION_SUBTRACT,
  EXPRESSION_MULTIPLY,
  EXPRESSION_DIVIDE,
  EXPRESSION_EQUAL,
  EXPRESSION_NOT_EQUAL,
  EXPRESSION_LESS,
  EXPRESSION_LESS_EQUAL,
  EXPRESSION_GREATER,
  EXPRESSION_GREATER_EQUAL,
} ExpressionKind;
struct Expression {
  ExpressionKind kind;
  SyntaxExpression* syntax; // ?
  Type* type;
  int64_t integer; // INTEGER
  char* string; // STRING
  size_t length; // STRING
  Variable* variable; // VARIABLE
  Function* function; // CALL, TRY
  ExpressionList arguments; // SYSCALL, CALL, SLICE
  Expression* operand; // CONVERT, WRAP, TAG, LENGTH, UNWRAP, TRY, DEREFERENCE, INDEX, NEGATE, ADDRESS
  Expression* index; // INDEX
  Expression* left; // Binary expressions
  Expression* right; // Binary expressions
};

typedef enum {
  STATEMENT_BLOCK,
  STATEMENT_VARIABLE,
  STATEMENT_ASSIGNMENT,
  STATEMENT_RETURN,
  STATEMENT_EXPRESSION,
  STATEMENT_IF,
  STATEMENT_WHILE,
  STATEMENT_BREAK,
  STATEMENT_CONTINUE,
} StatementKind;
struct Statement {
  StatementKind kind;
  SyntaxStatement* syntax;
  StatementList statements; // BLOCK
  Variable* variable; // VARIABLE
  Expression* target; // ASSIGNMENT
  Expression* expression; // VARIABLE, ASSIGNMENT, RETURN?, EXPRESSION, IF, WHILE
  Statement* then; // IF, WHILE
  Statement* otherwise; // IF?
};

struct Function {
  SyntaxFunction* syntax;
  char* name;
  VariableList parameters;
  VariableList locals;
  Type* type;
  Statement* body;
  int64_t return_offset; // Set by generator
};

struct Program {
  FunctionList functions;
};

Program* check(SyntaxProgram* program);
