#pragma once

#include "lexer.h"

typedef struct SyntaxType SyntaxType;
typedef struct SyntaxVariable SyntaxVariable;
typedef struct SyntaxTypeParameter SyntaxTypeParameter;
typedef struct SyntaxExpression SyntaxExpression;
typedef struct SyntaxStatement SyntaxStatement;
typedef struct SyntaxFunction SyntaxFunction;
typedef struct SyntaxProgram SyntaxProgram;

typedef struct { SyntaxType** items; size_t count, capacity; } SyntaxTypeList;
typedef struct { SyntaxVariable** items; size_t count, capacity; } SyntaxVariableList;
typedef struct { SyntaxTypeParameter** items; size_t count, capacity; } SyntaxTypeParameterList;
typedef struct { SyntaxExpression** items; size_t count, capacity; } SyntaxExpressionList;
typedef struct { SyntaxStatement** items; size_t count, capacity; } SyntaxStatementList;
typedef struct { SyntaxFunction** items; size_t count, capacity; } SyntaxFunctionList;

typedef enum {
  SYNTAX_TYPE_NAME,
  SYNTAX_TYPE_POINTER,
  SYNTAX_TYPE_SLICE,
  SYNTAX_TYPE_OPTIONAL,
} SyntaxTypeKind;
struct SyntaxType {
  SyntaxTypeKind kind;
  Location location;
  char* name; // NAME
  SyntaxType* base; // POINTER, SLICE, OPTIONAL
};

struct SyntaxVariable {
  Location location;
  char* name;
  SyntaxType* type;
};

struct SyntaxTypeParameter {
  Location location;
  char* name;
};

typedef enum {
  // Primary expressions
  SYNTAX_EXPRESSION_NULL,
  SYNTAX_EXPRESSION_BOOLEAN,
  SYNTAX_EXPRESSION_INTEGER,
  SYNTAX_EXPRESSION_STRING,
  SYNTAX_EXPRESSION_IDENTIFIER,

  // Built-in expressions
  SYNTAX_EXPRESSION_CAST,
  SYNTAX_EXPRESSION_LENGTH,
  SYNTAX_EXPRESSION_SYSCALL,
  SYNTAX_EXPRESSION_SIZE,
  SYNTAX_EXPRESSION_SLICE,

  // Unary postfix expressions
  SYNTAX_EXPRESSION_UNWRAP,
  SYNTAX_EXPRESSION_TRY,
  SYNTAX_EXPRESSION_DEREFERENCE,
  SYNTAX_EXPRESSION_INDEX,
  SYNTAX_EXPRESSION_CALL,

  // Unary prefix expressions
  SYNTAX_EXPRESSION_NEGATE,
  SYNTAX_EXPRESSION_ADDRESS,

  // Binary expressions
  SYNTAX_EXPRESSION_ADD,
  SYNTAX_EXPRESSION_SUBTRACT,
  SYNTAX_EXPRESSION_MULTIPLY,
  SYNTAX_EXPRESSION_DIVIDE,
  SYNTAX_EXPRESSION_EQUAL,
  SYNTAX_EXPRESSION_NOT_EQUAL,
  SYNTAX_EXPRESSION_LESS,
  SYNTAX_EXPRESSION_LESS_EQUAL,
  SYNTAX_EXPRESSION_GREATER,
  SYNTAX_EXPRESSION_GREATER_EQUAL,
} SyntaxExpressionKind;
struct SyntaxExpression {
  SyntaxExpressionKind kind;
  Location location;
  int64_t integer; // BOOLEAN, INTEGER
  char* string; // STRING
  size_t length; // STRING
  char* name; // IDENTIFIER
  SyntaxType* type; // CAST, SIZE, SLICE
  SyntaxTypeList type_arguments; // CALL
  SyntaxExpressionList arguments; // SYSCALL, SLICE, CALL
  SyntaxExpression* operand; // CAST, LENGTH, unary expressions
  SyntaxExpression* index; // INDEX
  SyntaxExpression* left; // Binary expressions
  SyntaxExpression* right; // Binary expressions
};

typedef enum {
  SYNTAX_STATEMENT_BLOCK,
  SYNTAX_STATEMENT_VARIABLE,
  SYNTAX_STATEMENT_ASSIGNMENT,
  SYNTAX_STATEMENT_RETURN,
  SYNTAX_STATEMENT_EXPRESSION,
  SYNTAX_STATEMENT_IF,
  SYNTAX_STATEMENT_WHILE,
  SYNTAX_STATEMENT_BREAK,
  SYNTAX_STATEMENT_CONTINUE,
} SyntaxStatementKind;
struct SyntaxStatement {
  SyntaxStatementKind kind;
  Location location;
  SyntaxStatementList statements; // BLOCK
  SyntaxVariable* variable; // VARIABLE
  SyntaxExpression* target; // ASSIGNMENT
  SyntaxExpression* expression; // VARIABLE, ASSIGNMENT, RETURN?, EXPRESSION, IF, WHILE
  SyntaxStatement* then; // IF, WHILE
  SyntaxStatement* otherwise; // IF?
};

struct SyntaxFunction {
  Location location;
  char* name;
  SyntaxTypeParameterList type_parameters;
  SyntaxVariableList parameters;
  SyntaxType* type; // ?
  SyntaxStatement* body;
};

struct SyntaxProgram {
  SyntaxFunctionList functions;
};

SyntaxProgram* parse(TokenList tokens);
