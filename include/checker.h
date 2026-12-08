#pragma once

#include "parser.h"

typedef struct CheckedType CheckedType;
typedef struct CheckedVariable CheckedVariable;
typedef struct CheckedExpression CheckedExpression;
typedef struct CheckedStatement CheckedStatement;
typedef struct CheckedFunction CheckedFunction;
typedef struct CheckedProgram CheckedProgram;

typedef enum {
  CHECKED_TYPE_VOID,
  CHECKED_TYPE_INTEGER,
  CHECKED_TYPE_POINTER,
  CHECKED_TYPE_SLICE,
  CHECKED_TYPE_OPTIONAL,
} CheckedTypeKind;
struct CheckedType {
  CheckedTypeKind kind;
  size_t size;

  bool is_signed; // INTEGER
  CheckedType* base; // POINTER, SLICE, OPTIONAL
};

struct CheckedVariable {
  CheckedVariable* next;
  SyntaxVariable* syntax;
  CheckedType* type;
  int64_t offset; // Set by generator
};

typedef enum {
  CHECKED_EXPRESSION_NULL,
  CHECKED_EXPRESSION_INTEGER,
  CHECKED_EXPRESSION_STRING,
  CHECKED_EXPRESSION_VARIABLE,

  CHECKED_EXPRESSION_CONVERT,
  CHECKED_EXPRESSION_WRAP,
  CHECKED_EXPRESSION_LENGTH,
  CHECKED_EXPRESSION_SYSCALL,
  CHECKED_EXPRESSION_SLICE,

  CHECKED_EXPRESSION_UNWRAP,
  CHECKED_EXPRESSION_DEREFERENCE,
  CHECKED_EXPRESSION_INDEX,
  CHECKED_EXPRESSION_CALL,

  CHECKED_EXPRESSION_NEGATE,
  CHECKED_EXPRESSION_ADDRESS,

  CHECKED_EXPRESSION_ADD,
  CHECKED_EXPRESSION_SUBTRACT,
  CHECKED_EXPRESSION_MULTIPLY,
  CHECKED_EXPRESSION_DIVIDE,
} CheckedExpressionKind;
struct CheckedExpression {
  CheckedExpression* next;
  CheckedExpressionKind kind;
  SyntaxExpression* syntax; // ?
  CheckedType* type;

  uint64_t integer; // INTEGER
  char* string; // STRING
  size_t length; // STRING
  CheckedVariable* variable; // VARIABLE
  CheckedFunction* function; // CALL
  CheckedExpression* arguments; // SYSCALL, CALL?, SLICE
  CheckedExpression* operand; // CONVERT, WRAP, LENGTH, UNWRAP, DEREFERENCE, INDEX, NEGATE, ADDRESS
  CheckedExpression* index; // INDEX
  CheckedExpression* left; // ADD, SUBTRACT, MULTIPLY, DIVIDE
  CheckedExpression* right; // ADD, SUBTRACT, MULTIPLY, DIVIDE
};

typedef enum {
  CHECKED_STATEMENT_BLOCK,
  CHECKED_STATEMENT_VARIABLE,
  CHECKED_STATEMENT_ASSIGNMENT,
  CHECKED_STATEMENT_RETURN,
  CHECKED_STATEMENT_EXPRESSION,
} CheckedStatementKind;
struct CheckedStatement {
  CheckedStatement* next;
  CheckedStatementKind kind;
  SyntaxStatement* syntax;
  CheckedStatement* statements; // BLOCK?
  CheckedVariable* variable; // VARIABLE
  CheckedExpression* target; // ASSIGNMENT
  CheckedExpression* expression; // VARIABLE, ASSIGNMENT, RETURN?, EXPRESSION
};

struct CheckedFunction {
  CheckedFunction* next;
  SyntaxFunction* syntax;
  char* name;
  CheckedVariable* parameters; // ?
  CheckedVariable* locals; // ?
  CheckedType* type;
  CheckedStatement* body;
  int64_t return_offset; // Set by generator
};

struct CheckedProgram {
  CheckedFunction* functions;
};

CheckedProgram* check(SyntaxProgram* program);
