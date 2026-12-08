#pragma once

#include "lexer.h"

typedef struct SyntaxType SyntaxType;
typedef struct SyntaxVariable SyntaxVariable;
typedef struct SyntaxTypeParameter SyntaxTypeParameter;
typedef struct SyntaxExpression SyntaxExpression;
typedef struct SyntaxStatement SyntaxStatement;
typedef struct SyntaxFunction SyntaxFunction;
typedef struct SyntaxProgram SyntaxProgram;

typedef enum {
  SYNTAX_TYPE_NAME,
  SYNTAX_TYPE_POINTER,
  SYNTAX_TYPE_SLICE,
  SYNTAX_TYPE_OPTIONAL,
} SyntaxTypeKind;
struct SyntaxType {
  SyntaxType* next;
  SyntaxTypeKind kind;

  char* name; // NAME
  SyntaxType* base; // POINTER, SLICE, OPTIONAL
};

struct SyntaxVariable {
  SyntaxVariable* next;
  char* name;
  SyntaxType* type;
};

struct SyntaxTypeParameter {
  SyntaxTypeParameter* next;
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
  SyntaxExpression* next;
  SyntaxExpressionKind kind;

  uint64_t integer; // INTEGER
  char* string; // STRING
  size_t length; // STRING
  char* name; // IDENTIFIER
  SyntaxType* type; // CAST, SIZE, SLICE
  SyntaxExpression* callee; // CALL
  SyntaxType* type_arguments; // CALL?
  SyntaxExpression* arguments; // SYSCALL, CALL?, SLICE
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
  SyntaxStatement* next;
  SyntaxStatementKind kind;
  SyntaxStatement* statements; // BLOCK?
  SyntaxVariable* variable; // VARIABLE
  SyntaxExpression* target; // ASSIGNMENT
  SyntaxExpression* expression; // VARIABLE, ASSIGNMENT, RETURN?, EXPRESSION
};

struct SyntaxFunction {
  SyntaxFunction* next;
  char* name;
  SyntaxTypeParameter* type_parameters; // ?
  SyntaxVariable* parameters; // ?
  SyntaxType* type; // ?
  SyntaxStatement* body;
};

struct SyntaxProgram {
  SyntaxFunction* functions;
};

SyntaxProgram* parse(Token* tokens);
