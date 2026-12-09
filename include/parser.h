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
  char* name; // NAME
  SyntaxType* base; // POINTER, SLICE, OPTIONAL
};

struct SyntaxVariable {
  char* name;
  SyntaxType* type;
};

struct SyntaxTypeParameter {
  char* name;
};

typedef enum {
  SYNTAX_EXPRESSION_NULL,
  SYNTAX_EXPRESSION_INTEGER,
  SYNTAX_EXPRESSION_STRING,
  SYNTAX_EXPRESSION_IDENTIFIER,

  SYNTAX_EXPRESSION_CAST,
  SYNTAX_EXPRESSION_LENGTH,
  SYNTAX_EXPRESSION_SYSCALL,
  SYNTAX_EXPRESSION_SIZE,
  SYNTAX_EXPRESSION_SLICE,

  SYNTAX_EXPRESSION_UNWRAP,
  SYNTAX_EXPRESSION_DEREFERENCE,
  SYNTAX_EXPRESSION_INDEX,
  SYNTAX_EXPRESSION_CALL,

  SYNTAX_EXPRESSION_NEGATE,
  SYNTAX_EXPRESSION_ADDRESS,

  SYNTAX_EXPRESSION_ADD,
  SYNTAX_EXPRESSION_SUBTRACT,
  SYNTAX_EXPRESSION_MULTIPLY,
  SYNTAX_EXPRESSION_DIVIDE,
} SyntaxExpressionKind;
struct SyntaxExpression {
  SyntaxExpressionKind kind;
  uint64_t integer; // INTEGER
  char* string; // STRING
  size_t length; // STRING
  char* name; // IDENTIFIER
  SyntaxType* type; // CAST, SIZE, SLICE
  SyntaxExpression* callee; // CALL
  SyntaxTypeList type_arguments; // CALL
  SyntaxExpressionList arguments; // SYSCALL, CALL, SLICE
  SyntaxExpression* operand; // CAST, LENGTH, UNWRAP, DEREFERENCE, INDEX, NEGATE, ADDRESS
  SyntaxExpression* index; // INDEX
  SyntaxExpression* left; // ADD, SUBTRACT, MULTIPLY, DIVIDE
  SyntaxExpression* right; // ADD, SUBTRACT, MULTIPLY, DIVIDE
};

typedef enum {
  SYNTAX_STATEMENT_BLOCK,
  SYNTAX_STATEMENT_VARIABLE,
  SYNTAX_STATEMENT_ASSIGNMENT,
  SYNTAX_STATEMENT_RETURN,
  SYNTAX_STATEMENT_EXPRESSION,
} SyntaxStatementKind;
struct SyntaxStatement {
  SyntaxStatementKind kind;
  SyntaxStatementList statements; // BLOCK
  SyntaxVariable* variable; // VARIABLE
  SyntaxExpression* target; // ASSIGNMENT
  SyntaxExpression* expression; // VARIABLE, ASSIGNMENT, RETURN?, EXPRESSION
};

struct SyntaxFunction {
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
