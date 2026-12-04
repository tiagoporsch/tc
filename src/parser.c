#include "parser.h"
#include "lexer.h"

#include <assert.h>
#include <stdlib.h>
#include <string.h>

#include "util.h"

static bool peek(Token** cursor, const char* text) {
  return strncmp(text, (*cursor)->text, (*cursor)->length) == 0;
}

static void expect(Token** cursor, const char* text) {
  if (strncmp(text, (*cursor)->text, (*cursor)->length)) {
    error("expected %s", text);
  }
  *cursor = (*cursor)->next;
}

static bool optional(Token** cursor, const char* text) {
  if (peek(cursor, text)) {
    *cursor = (*cursor)->next;
    return true;
  }
  return false;
}

// literal
Literal* parse_literal(Token** cursor) {
  Literal* literal = calloc(1, sizeof(Literal));

  if ((*cursor)->kind == TOKEN_INTEGER) {
    literal->kind = LITERAL_INTEGER;
    literal->integer = (*cursor)->integer;
    *cursor = (*cursor)->next;
    return literal;
  }

  error("expected a literal");
}

// identifier
Identifier* parse_identifier(Token** cursor) {
  Identifier* identifier = calloc(1, sizeof(Identifier));

  if ((*cursor)->kind == TOKEN_IDENTIFIER) {
    identifier->text = (*cursor)->text;
    identifier->length = (*cursor)->length;
    *cursor = (*cursor)->next;
    return identifier;
  }

  error("expected an identifier");
}

// 'i64'
Type* parse_type(Token** cursor) {
  Type* type = calloc(1, sizeof(Type));

  if (optional(cursor, "i64")) {
    type->kind = TYPE_I64;
    return type;
  }

  error("expected a type");
}

// literal
Expression* parse_expression(Token** cursor) {
  Expression* expression = calloc(1, sizeof(Expression));

  if ((*cursor)->kind == TOKEN_INTEGER) {
    expression->kind = EXPRESSION_LITERAL;
    expression->literal = parse_literal(cursor);
    return expression;
  }
  
  error("expected an expression");
}

// '{' statement* '}'
// 'return' expression? ';'
Statement* parse_statement(Token** cursor) {
  Statement* statement = calloc(1, sizeof(Statement));

  if (optional(cursor, "{")) {
    statement->kind = STATEMENT_BLOCK;
    Statement head, *tail = &head;
    while (!optional(cursor, "}")) {
      tail = tail->next = parse_statement(cursor);
    }
    statement->statements = head.next;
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

  error("expected a statement");
}

// 'fn' identifier '(' ')' (':' identifier)? statement
Function* parse_function(Token** cursor) {
  Function* function = calloc(1, sizeof(Function));

  expect(cursor, "fn");
  function->name = parse_identifier(cursor);
  expect(cursor, "(");
  expect(cursor, ")");
  if (optional(cursor, ":")) {
    function->type = parse_type(cursor);
  }
  function->statement = parse_statement(cursor);

  return function;
}

Program* parse(Token* tokens) {
  Program* program = calloc(1, sizeof(Program));

  Token** cursor = &tokens;
  Function functions_head, *functions_tail = &functions_head;

  while ((*cursor)->kind != TOKEN_EOF) {
    if (peek(cursor, "fn")) {
      functions_tail = functions_tail->next = parse_function(&tokens);
      continue;
    }

    error("expected a function");
  }

  program->functions = functions_head.next;
  return program;
}
