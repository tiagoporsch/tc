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

// '[' ']' type
// '*' type
// '?' type
// identifier
SyntaxType* parse_type(Token** cursor) {
  SyntaxType* type = calloc(1, sizeof(SyntaxType));

  if (optional(cursor, "[")) {
    expect(cursor, "]");
    type->kind = SYNTAX_TYPE_SLICE;
    type->base = parse_type(cursor);
    return type;
  }

  if (optional(cursor, "*")) {
    type->kind = SYNTAX_TYPE_POINTER;
    type->base = parse_type(cursor);
    return type;
  }

  if (optional(cursor, "?")) {
    type->kind = SYNTAX_TYPE_OPTIONAL;
    type->base = parse_type(cursor);
    return type;
  }

  if ((*cursor)->kind == TOKEN_IDENTIFIER) {
    type->kind = SYNTAX_TYPE_NAME;
    type->name = expect_identifier(cursor);
    return type;
  }

  error("expected a type");
}

SyntaxExpression* parse_expression(Token** cursor);

// 'as' '(' type ',' expression ')'
// 'len' '(' expression ')'
// 'sizeof' '(' type ')'
// 'slice' '(' type ',' expression ',' expression ')'
// 'syscall' '(' expression (',' expression)* ')'
SyntaxExpression* parse_builtin(Token** cursor) {
  SyntaxExpression* expression = calloc(1, sizeof(SyntaxExpression));

  if (optional(cursor, "as")) {
    expression->kind = SYNTAX_EXPRESSION_CAST;
    expect(cursor, "(");
    expression->type = parse_type(cursor);
    expect(cursor, ",");
    expression->operand = parse_expression(cursor);
    expect(cursor, ")");
    return expression;
  }

  if (optional(cursor, "len")) {
    expression->kind = SYNTAX_EXPRESSION_LENGTH;
    expect(cursor, "(");
    expression->operand = parse_expression(cursor);
    expect(cursor, ")");
    return expression;
  }

  if (optional(cursor, "sizeof")) {
    expression->kind = SYNTAX_EXPRESSION_SIZE;
    expect(cursor, "(");
    expression->type = parse_type(cursor);
    expect(cursor, ")");
    return expression;
  }

  if (optional(cursor, "slice")) {
    expression->kind = SYNTAX_EXPRESSION_SLICE;
    expect(cursor, "(");
    expression->type = parse_type(cursor);
    expect(cursor, ",");
    expression->arguments = parse_expression(cursor);
    expect(cursor, ",");
    expression->arguments->next = parse_expression(cursor);
    expect(cursor, ")");
    return expression;
  }

  if (optional(cursor, "syscall")) {
    expression->kind = SYNTAX_EXPRESSION_SYSCALL;
    expect(cursor, "(");
    SyntaxExpression head = {}, *tail = &head;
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
// '@' builtin
// identifier
// string
// integer
// 'null'
SyntaxExpression* parse_primary(Token** cursor) {
  if (optional(cursor, "(")) {
    SyntaxExpression* expression = parse_expression(cursor);
    expect(cursor, ")");
    return expression;
  }

  if (optional(cursor, "@")) {
    return parse_builtin(cursor);
  }

  if ((*cursor)->kind == TOKEN_IDENTIFIER) {
    SyntaxExpression* expression = calloc(1, sizeof(SyntaxExpression));
    expression->kind = SYNTAX_EXPRESSION_IDENTIFIER;
    expression->name = expect_identifier(cursor);
    return expression;
  }

  if ((*cursor)->kind == TOKEN_STRING) {
    SyntaxExpression* expression = calloc(1, sizeof(SyntaxExpression));
    expression->kind = SYNTAX_EXPRESSION_STRING;
    expression->string = (*cursor)->string;
    expression->length = (*cursor)->length;
    *cursor = (*cursor)->next;
    return expression;
  }

  if ((*cursor)->kind == TOKEN_INTEGER) {
    SyntaxExpression* expression = calloc(1, sizeof(SyntaxExpression));
    expression->kind = SYNTAX_EXPRESSION_INTEGER;
    expression->integer = (*cursor)->integer;
    *cursor = (*cursor)->next;
    return expression;
  }

  if (optional(cursor, "null")) {
    SyntaxExpression* expression = calloc(1, sizeof(SyntaxExpression));
    expression->kind = SYNTAX_EXPRESSION_NULL;
    return expression;
  }

  error("expected an expression");
}

// primary postfix*
//
// postfix:
//   ('.' '<' type, '>')? '(' expression,? ')'
//   '[' expression ']'
//   '.' '*'
//   '!'
SyntaxExpression* parse_postfix(Token** cursor) {
  SyntaxExpression* expression = parse_primary(cursor);

  // TODO: This might have a few edge cases.
  SyntaxType* type_arguments = nullptr;

  while (true) {
    if (optional(cursor, "(")) {
      SyntaxExpression* call = calloc(1, sizeof(SyntaxExpression));
      call->kind = SYNTAX_EXPRESSION_CALL;
      call->callee = expression;
      call->type_arguments = type_arguments;
      type_arguments = nullptr;
      SyntaxExpression head = {}, *tail = &head;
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
      SyntaxExpression* index = calloc(1, sizeof(SyntaxExpression));
      index->kind = SYNTAX_EXPRESSION_INDEX;
      index->operand = expression;
      index->index = parse_expression(cursor);
      expect(cursor, "]");
      expression = index;
      continue;
    }

    if (optional(cursor, ".")) {
      if (optional(cursor, "<")) {
        SyntaxType head = {}, *tail = &head;
        do {
          tail = tail->next = parse_type(cursor);
        } while (optional(cursor, ","));
        expect(cursor, ">");
        type_arguments = head.next;
        if (!peek(cursor, "(")) {
          error("expected (");
        }
        continue;
      }

      if (optional(cursor, "*")) {
        SyntaxExpression* dereference = calloc(1, sizeof(SyntaxExpression));
        dereference->kind = SYNTAX_EXPRESSION_DEREFERENCE;
        dereference->operand = expression;
        expression = dereference;
        continue;
      }

      error("expected < or *");
    }

    if (optional(cursor, "!")) {
      SyntaxExpression* unwrap = calloc(1, sizeof(SyntaxExpression));
      unwrap->kind = SYNTAX_EXPRESSION_UNWRAP;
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
SyntaxExpression* parse_unary(Token** cursor) {
  if (optional(cursor, "-")) {
    SyntaxExpression* expression = calloc(1, sizeof(SyntaxExpression));
    expression->kind = SYNTAX_EXPRESSION_NEGATE;
    expression->operand = parse_unary(cursor);
    return expression;
  }

  if (optional(cursor, "&")) {
    SyntaxExpression* expression = calloc(1, sizeof(SyntaxExpression));
    expression->kind = SYNTAX_EXPRESSION_ADDRESS;
    expression->operand = parse_unary(cursor);
    return expression;
  }

  return parse_postfix(cursor);
}

// unary (('*' | '/') unary)*
SyntaxExpression* parse_multiplicative(Token** cursor) {
  SyntaxExpression* expression = parse_unary(cursor);

  while (peek(cursor, "*") || peek(cursor, "/")) {
    SyntaxExpression* binary = calloc(1, sizeof(SyntaxExpression));
    if (optional(cursor, "*")) {
      binary->kind = SYNTAX_EXPRESSION_MULTIPLY;
    } else if (optional(cursor, "/")) {
      binary->kind = SYNTAX_EXPRESSION_DIVIDE;
    }
    binary->left = expression;
    binary->right = parse_unary(cursor);
    expression = binary;
  }

  return expression;
}

// multiplicative (('+' | '-') multiplicative)*
SyntaxExpression* parse_additive(Token** cursor) {
  SyntaxExpression* expression = parse_multiplicative(cursor);

  while (peek(cursor, "+") || peek(cursor, "-")) {
    SyntaxExpression* binary = calloc(1, sizeof(SyntaxExpression));
    if (optional(cursor, "+")) {
      binary->kind = SYNTAX_EXPRESSION_ADD;
    } else if (optional(cursor, "-")) {
      binary->kind = SYNTAX_EXPRESSION_SUBTRACT;
    }
    binary->left = expression;
    binary->right = parse_multiplicative(cursor);
    expression = binary;
  }

  return expression;
}

// additive
SyntaxExpression* parse_expression(Token** cursor) {
  return parse_additive(cursor);
}

// '{' statement* '}'
// 'var' identifier ':' type '=' expression ';'
// 'return' expression? ';'
// expression ('=' expression)? ';'
SyntaxStatement* parse_statement(Token** cursor) {
  SyntaxStatement* statement = calloc(1, sizeof(SyntaxStatement));

  if (optional(cursor, "{")) {
    statement->kind = SYNTAX_STATEMENT_BLOCK;
    SyntaxStatement head = {}, *tail = &head;
    while (!optional(cursor, "}")) {
      tail = tail->next = parse_statement(cursor);
    }
    statement->statements = head.next;
    return statement;
  }

  if (optional(cursor, "var")) {
    statement->kind = SYNTAX_STATEMENT_VARIABLE;
    statement->variable = calloc(1, sizeof(SyntaxVariable));
    statement->variable->name = expect_identifier(cursor);
    expect(cursor, ":");
    statement->variable->type = parse_type(cursor);
    expect(cursor, "=");
    statement->expression = parse_expression(cursor);
    expect(cursor, ";");
    return statement;
  }

  if (optional(cursor, "return")) {
    statement->kind = SYNTAX_STATEMENT_RETURN;
    if (!optional(cursor, ";")) {
      statement->expression = parse_expression(cursor);
      expect(cursor, ";");
    }
    return statement;
  }

  SyntaxExpression* expression = parse_expression(cursor);
  if (optional(cursor, "=")) {
    statement->kind = SYNTAX_STATEMENT_ASSIGNMENT;
    statement->target = expression;
    statement->expression = parse_expression(cursor);
  } else {
    statement->kind = SYNTAX_STATEMENT_EXPRESSION;
    statement->expression = expression;
  }
  expect(cursor, ";");

  return statement;
}

// identifier ':' type
SyntaxVariable* parse_parameter(Token** cursor) {
  SyntaxVariable* parameter = calloc(1, sizeof(SyntaxVariable));
  parameter->name = expect_identifier(cursor);
  expect(cursor, ":");
  parameter->type = parse_type(cursor);
  return parameter;
}

// 'fn' identifier ('<' identifier, '>')? '(' parameter,? ')' (':' type)? statement
static SyntaxFunction* parse_function(Token** cursor) {
  SyntaxFunction* function = calloc(1, sizeof(SyntaxFunction));

  expect(cursor, "fn");
  function->name = expect_identifier(cursor);

  if (optional(cursor, "<")) {
    SyntaxTypeParameter head = {}, *tail = &head;
    do {
      tail = tail->next = calloc(1, sizeof(SyntaxTypeParameter));
      tail->name = expect_identifier(cursor);
    } while (optional(cursor, ","));
    expect(cursor, ">");
    function->type_parameters = head.next;
  }

  expect(cursor, "(");
  SyntaxVariable head = {}, *tail = &head;
  if (!optional(cursor, ")")) {
    do {
      tail = tail->next = parse_parameter(cursor);
    } while (optional(cursor, ","));
    expect(cursor, ")");
  }
  function->parameters = head.next;
  if (optional(cursor, ":")) {
    function->type = parse_type(cursor);
  }
  function->body = parse_statement(cursor);

  return function;
}

// function*
SyntaxProgram* parse(Token* tokens) {
  SyntaxProgram* program = calloc(1, sizeof(SyntaxProgram));

  Token** cursor = &tokens;
  SyntaxFunction functions_head = {}, *functions_tail = &functions_head;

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
