#include "parser.h"
#include "lexer.h"

#include <assert.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

#include "util.h"

static bool peek(Token** cursor, const char* text) {
  return !strcmp((*cursor)->text, text);
}

static void expect(Token** cursor, const char* text) {
  if (!peek(cursor, text)) {
    error("expected %s", text);
  }
  *cursor = (*cursor)->next;
}

static char* expect_identifier(Token** cursor) {
  if ((*cursor)->kind != TOKEN_IDENTIFIER) {
    error("expected an identifier");
  }
  char* identifier = (*cursor)->text;
  *cursor = (*cursor)->next;
  return identifier;
}

static bool optional(Token** cursor, const char* text) {
  if (!peek(cursor, text)) {
    return false;
  }
  *cursor = (*cursor)->next;
  return true;
}

// '*' type
// '[' ']' type
// '?' type
// type_integer
Type* parse_type(Token** cursor) {
  Type* type = calloc(1, sizeof(Type));

  if (optional(cursor, "*")) {
    type->kind = TYPE_POINTER;
    type->size = 8;
    type->base = parse_type(cursor);
    return type;
  }

  if (optional(cursor, "[")) {
    expect(cursor, "]");
    type->kind = TYPE_SLICE;
    type->size = 16;
    type->base = parse_type(cursor);
    return type;
  }

  if (optional(cursor, "?")) {
    type->kind = TYPE_OPTIONAL;
    type->base = parse_type(cursor);
    type->size = 8 + type->base->size;
    return type;
  }

  static const struct {
    const char* name;
    size_t size;
    bool is_signed;
  } integer_types[] = {
    { "i8", 1, true }, { "i16", 2, true }, { "i32", 4, true }, { "i64", 8, true },
    { "u8", 1, false }, { "u16", 2, false }, { "u32", 4, false }, { "u64", 8, false },
  };
  for (size_t i = 0; i < countof(integer_types); i++) {
    if (optional(cursor, integer_types[i].name)) {
      type->kind = TYPE_INTEGER;
      type->size = integer_types[i].size;
      type->is_signed = integer_types[i].is_signed;
      return type;
    }
  }

  error("expected a type");
}

Expression* parse_expression(Token** cursor);

// '@' 'as' '(' type ',' expression ')'
// '@' 'len' '(' expression ')'
// '@' 'sizeof' '(' type ')'
Expression* parse_builtin(Token** cursor) {
  Expression* expression = calloc(1, sizeof(Expression));

  expect(cursor, "@");

  if (optional(cursor, "as")) {
    expression->kind = EXPRESSION_CAST;
    expect(cursor, "(");
    expression->type = parse_type(cursor);
    expect(cursor, ",");
    expression->operand = parse_expression(cursor);
    expect(cursor, ")");
    return expression;
  }

  if (optional(cursor, "len")) {
    expression->kind = EXPRESSION_LENGTH;
    expect(cursor, "(");
    expression->operand = parse_expression(cursor);
    expect(cursor, ")");
    return expression;
  }

  if (optional(cursor, "syscall")) {
    expression->kind = EXPRESSION_SYSCALL;
    expect(cursor, "(");
    Expression head = {}, *tail = &head;
    do {
      tail = tail->next = parse_expression(cursor);
    } while (optional(cursor, ","));
    expect(cursor, ")");
    expression->arguments = head.next;
    return expression;
  }

  error("unknown builtin '@%s'", expect_identifier(cursor));
}

// '(' expression ')'
// builtin
// identifier
// string
// integer
// 'null'
Expression* parse_primary(Token** cursor) {
  if (optional(cursor, "(")) {
    Expression* expression = parse_expression(cursor);
    expect(cursor, ")");
    return expression;
  }

  if (peek(cursor, "@")) {
    return parse_builtin(cursor);
  }

  Expression* expression = calloc(1, sizeof(Expression));

  if ((*cursor)->kind == TOKEN_INTEGER) {
    expression->kind = EXPRESSION_INTEGER;
    expression->integer = (*cursor)->integer;
    *cursor = (*cursor)->next;
    return expression;
  }

  if ((*cursor)->kind == TOKEN_STRING) {
    expression->kind = EXPRESSION_STRING;
    expression->string = (*cursor)->string;
    expression->length = (*cursor)->length;
    *cursor = (*cursor)->next;
    return expression;
  }

  if ((*cursor)->kind == TOKEN_IDENTIFIER) {
    expression->kind = EXPRESSION_IDENTIFIER;
    expression->name = expect_identifier(cursor);
    return expression;
  }

  if (optional(cursor, "null")) {
    expression->kind = EXPRESSION_NULL;
    return expression;
  }

  error("expected an expression");
}

// primary postfix*
//
// postfix:
//   '(' (expression (',' expression)*)? ')'
//   '[' expression ']'
//   '.' '*'
//   '!'
Expression* parse_postfix(Token** cursor) {
  Expression* expression = parse_primary(cursor);

  while (true) {
    if (optional(cursor, "(")) {
      Expression* call = calloc(1, sizeof(Expression));
      call->kind = EXPRESSION_CALL;
      call->callee = expression;
      Expression head = {}, *tail = &head;
      if (!optional(cursor, ")")) {
        do {
          tail = tail->next = parse_expression(cursor);
        } while (optional(cursor, ","));
        expect(cursor, ")");
      }
      call->arguments = head.next;
      expression = call;
      continue;
    }

    if (optional(cursor, "[")) {
      Expression* index = calloc(1, sizeof(Expression));
      index->kind = EXPRESSION_INDEX;
      index->operand = expression;
      index->index = parse_expression(cursor);
      expect(cursor, "]");
      expression = index;
      continue;
    }

    if (optional(cursor, ".")) {
      expect(cursor, "*");
      Expression* dereference = calloc(1, sizeof(Expression));
      dereference->kind = EXPRESSION_DEREFERENCE;
      dereference->operand = expression;
      expression = dereference;
      continue;
    }

    if (optional(cursor, "!")) {
      Expression* unwrap = calloc(1, sizeof(Expression));
      unwrap->kind = EXPRESSION_UNWRAP;
      unwrap->operand = expression;
      expression = unwrap;
      continue;
    }

    return expression;
  }
}

// '-' unary
// '&' unary
// postfix
Expression* parse_unary(Token** cursor) {
  if (optional(cursor, "-")) {
    Expression* expression = calloc(1, sizeof(Expression));
    expression->kind = EXPRESSION_NEGATE;
    expression->operand = parse_unary(cursor);
    return expression;
  }

  if (optional(cursor, "&")) {
    Expression* expression = calloc(1, sizeof(Expression));
    expression->kind = EXPRESSION_ADDRESS;
    expression->operand = parse_unary(cursor);
    return expression;
  }

  return parse_postfix(cursor);
}

// unary (('*' | '/') unary)*
Expression* parse_multiplicative(Token** cursor) {
  Expression* expression = parse_unary(cursor);

  while (peek(cursor, "*") || peek(cursor, "/")) {
    Expression* binary = calloc(1, sizeof(Expression));
    if (optional(cursor, "*")) {
      binary->kind = EXPRESSION_MULTIPLY;
    } else if (optional(cursor, "/")) {
      binary->kind = EXPRESSION_DIVIDE;
    }
    binary->left = expression;
    binary->right = parse_unary(cursor);
    expression = binary;
  }

  return expression;
}

// multiplicative (('+' | '-') multiplicative)*
Expression* parse_additive(Token** cursor) {
  Expression* expression = parse_multiplicative(cursor);

  while (peek(cursor, "+") || peek(cursor, "-")) {
    Expression* binary = calloc(1, sizeof(Expression));
    if (optional(cursor, "+")) {
      binary->kind = EXPRESSION_ADD;
    } else if (optional(cursor, "-")) {
      binary->kind = EXPRESSION_SUBTRACT;
    }
    binary->left = expression;
    binary->right = parse_multiplicative(cursor);
    expression = binary;
  }

  return expression;
}

// additive
Expression* parse_expression(Token** cursor) {
  return parse_additive(cursor);
}

// '{' statement* '}'
// 'var' identifier ':' type '=' expression ';'
// 'return' expression? ';'
// expression ('=' expression)? ';'
Statement* parse_statement(Token** cursor) {
  Statement* statement = calloc(1, sizeof(Statement));

  if (optional(cursor, "{")) {
    statement->kind = STATEMENT_BLOCK;
    Statement head = {}, *tail = &head;
    while (!optional(cursor, "}")) {
      tail = tail->next = parse_statement(cursor);
    }
    statement->statements = head.next;
    return statement;
  }

  if (optional(cursor, "var")) {
    statement->kind = STATEMENT_VARIABLE;
    statement->variable = calloc(1, sizeof(Variable));
    statement->variable->name = expect_identifier(cursor);
    expect(cursor, ":");
    statement->variable->type = parse_type(cursor);
    expect(cursor, "=");
    statement->expression = parse_expression(cursor);
    expect(cursor, ";");
    return statement;
  }

  if (optional(cursor, "return")) {
    statement->kind = STATEMENT_RETURN;
    if (!optional(cursor, ";")) {
      statement->expression = parse_expression(cursor);
      expect(cursor, ";");
    }
    return statement;
  }

  Expression* expression = parse_expression(cursor);
  if (optional(cursor, "=")) {
    statement->kind = STATEMENT_ASSIGNMENT;
    statement->target = expression;
    statement->expression = parse_expression(cursor);
  } else {
    statement->kind = STATEMENT_EXPRESSION;
    statement->expression = expression;
  }
  expect(cursor, ";");

  return statement;
}

// identifier ':' type
Variable* parse_parameter(Token** cursor) {
  Variable* parameter = calloc(1, sizeof(Variable));
  parameter->name = expect_identifier(cursor);
  expect(cursor, ":");
  parameter->type = parse_type(cursor);
  return parameter;
}

// 'fn' identifier '(' (parameter (',' parameter)*)? ')' (':' type)? statement
Function* parse_function(Token** cursor) {
  Function* function = calloc(1, sizeof(Function));

  expect(cursor, "fn");
  function->name = expect_identifier(cursor);
  expect(cursor, "(");
  Variable head = {}, *tail = &head;
  if (!optional(cursor, ")")) {
    do {
      tail = tail->next = parse_parameter(cursor);
    } while (optional(cursor, ","));
    expect(cursor, ")");
  }
  function->parameters = head.next;
  if (optional(cursor, ":")) {
    function->type = parse_type(cursor);
  } else {
    function->type = calloc(1, sizeof(Type));
    function->type->kind = TYPE_VOID;
  }
  function->statement = parse_statement(cursor);

  return function;
}

// function*
Program* parse(Token* tokens) {
  Program* program = calloc(1, sizeof(Program));

  Token** cursor = &tokens;
  Function functions_head = {}, *functions_tail = &functions_head;

  while ((*cursor)->kind != TOKEN_EOF) {
    if (peek(cursor, "fn")) {
      functions_tail = functions_tail->next = parse_function(cursor);
      continue;
    }

    error("expected a function");
  }

  program->functions = functions_head.next;
  return program;
}
