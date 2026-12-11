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
  if (!peek(cursor, text))
    error_at((*cursor)->location, "expected %s", text);
  (*cursor)++;
}

static char* expect_identifier(Token** cursor) {
  if ((*cursor)->kind != TOKEN_IDENTIFIER)
    error_at((*cursor)->location, "expected an identifier");
  return (*cursor)++->text;
}

static bool optional(Token** cursor, const char* text) {
  if (!peek(cursor, text))
    return false;
  (*cursor)++;
  return true;
}

// '[' ']' type
// '*' type
// '?' type
// identifier
SyntaxType* parse_type(Token** cursor) {
  SyntaxType* type = calloc(1, sizeof(SyntaxType));
  type->location = (*cursor)->location;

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

  error_at((*cursor)->location, "expected a type");
}

SyntaxExpression* parse_expression(Token** cursor);

// '@' 'as' '(' type ',' expression ')'
// '@' 'len' '(' expression ')'
// '@' 'sizeof' '(' type ')'
// '@' 'slice' '(' type ',' expression ',' expression ')'
// '@' 'syscall' '(' expression (',' expression)* ')'
SyntaxExpression* parse_expression_builtin(Token** cursor) {
  SyntaxExpression* expression = calloc(1, sizeof(SyntaxExpression));
  expression->location = (*cursor)->location;
  expect(cursor, "@");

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
    append(&expression->arguments, parse_expression(cursor));
    expect(cursor, ",");
    append(&expression->arguments, parse_expression(cursor));
    expect(cursor, ")");
    return expression;
  }

  if (optional(cursor, "syscall")) {
    expression->kind = SYNTAX_EXPRESSION_SYSCALL;
    expect(cursor, "(");
    do append(&expression->arguments, parse_expression(cursor));
    while (optional(cursor, ","));
    expect(cursor, ")");
    return expression;
  }

  error_at(expression->location, "unknown builtin");
}

// '(' expression ')'
// builtin
// identifier
// string
// integer
// 'true'
// 'false'
// 'null'
SyntaxExpression* parse_expression_primary(Token** cursor) {
  if (optional(cursor, "(")) {
    SyntaxExpression* expression = parse_expression(cursor);
    expect(cursor, ")");
    return expression;
  }

  if (peek(cursor, "@")) {
    return parse_expression_builtin(cursor);
  }

  SyntaxExpression* expression = calloc(1, sizeof(SyntaxExpression));
  expression->location = (*cursor)->location;

  if ((*cursor)->kind == TOKEN_IDENTIFIER) {
    expression->kind = SYNTAX_EXPRESSION_IDENTIFIER;
    expression->name = expect_identifier(cursor);
    return expression;
  }

  if ((*cursor)->kind == TOKEN_STRING) {
    expression->kind = SYNTAX_EXPRESSION_STRING;
    expression->string = (*cursor)->string;
    expression->length = (*cursor)->length;
    (*cursor)++;
    return expression;
  }

  if ((*cursor)->kind == TOKEN_INTEGER) {
    expression->kind = SYNTAX_EXPRESSION_INTEGER;
    expression->integer = (*cursor)->integer;
    (*cursor)++;
    return expression;
  }

  if (optional(cursor, "null")) {
    expression->kind = SYNTAX_EXPRESSION_NULL;
    return expression;
  }

  if (peek(cursor, "true") || peek(cursor, "false")) {
    expression->kind = SYNTAX_EXPRESSION_BOOLEAN;
    expression->integer = peek(cursor, "true");
    (*cursor)++;
    return expression;
  }

  error_at((*cursor)->location, "expected an expression");
}

// primary postfix*
//
// postfix:
//   ('.' '<' type, '>')? '(' expression,? ')'
//   '[' expression ']'
//   '.' '*'
//   '!'
//   '?'
SyntaxExpression* parse_expression_postfix(Token** cursor) {
  SyntaxExpression* expression = parse_expression_primary(cursor);

  while (true) {
    Location location = (*cursor)->location;
    bool generic = peek(cursor, ".") && !strcmp((*cursor)[1].text, "<");
    if (generic || optional(cursor, "(")) {
      SyntaxExpression* call = calloc(1, sizeof(SyntaxExpression));
      call->kind = SYNTAX_EXPRESSION_CALL;
      call->location = location;
      call->operand = expression;
      if (generic) {
        expect(cursor, ".");
        expect(cursor, "<");
        do append(&call->type_arguments, parse_type(cursor));
        while (optional(cursor, ","));
        expect(cursor, ">");
        expect(cursor, "(");
      }
      if (!optional(cursor, ")")) {
        do append(&call->arguments, parse_expression(cursor));
        while (optional(cursor, ","));
        expect(cursor, ")");
      }
      expression = call;
      continue;
    }

    if (optional(cursor, "[")) {
      SyntaxExpression* index = calloc(1, sizeof(SyntaxExpression));
      index->kind = SYNTAX_EXPRESSION_INDEX;
      index->location = location;
      index->operand = expression;
      index->index = parse_expression(cursor);
      expect(cursor, "]");
      expression = index;
      continue;
    }

    if (optional(cursor, ".")) {
      expect(cursor, "*");
      SyntaxExpression* dereference = calloc(1, sizeof(SyntaxExpression));
      dereference->kind = SYNTAX_EXPRESSION_DEREFERENCE;
      dereference->location = location;
      dereference->operand = expression;
      expression = dereference;
      continue;
    }

    if (optional(cursor, "!")) {
      SyntaxExpression* unwrap = calloc(1, sizeof(SyntaxExpression));
      unwrap->kind = SYNTAX_EXPRESSION_UNWRAP;
      unwrap->location = location;
      unwrap->operand = expression;
      expression = unwrap;
      continue;
    }

    if (optional(cursor, "?")) {
      SyntaxExpression* try = calloc(1, sizeof(SyntaxExpression));
      try->kind = SYNTAX_EXPRESSION_TRY;
      try->location = location;
      try->operand = expression;
      expression = try;
      continue;
    }

    return expression;
  }
}

// '-' unary
// '&' unary
// postfix
SyntaxExpression* parse_expression_unary(Token** cursor) {
  Location location = (*cursor)->location;

  if (optional(cursor, "-")) {
    SyntaxExpression* expression = calloc(1, sizeof(SyntaxExpression));
    expression->kind = SYNTAX_EXPRESSION_NEGATE;
    expression->location = location;
    expression->operand = parse_expression_unary(cursor);
    return expression;
  }

  if (optional(cursor, "&")) {
    SyntaxExpression* expression = calloc(1, sizeof(SyntaxExpression));
    expression->kind = SYNTAX_EXPRESSION_ADDRESS;
    expression->location = location;
    expression->operand = parse_expression_unary(cursor);
    return expression;
  }

  return parse_expression_postfix(cursor);
}

// unary (operator binary)*
SyntaxExpression* parse_expression_binary(Token** cursor, int minimum) {
  static const struct {
    char* text;
    int precedence;
    SyntaxExpressionKind kind;
  } operators[] = {
    { "*", 3, SYNTAX_EXPRESSION_MULTIPLY },
    { "/", 3, SYNTAX_EXPRESSION_DIVIDE },
    { "+", 2, SYNTAX_EXPRESSION_ADD },
    { "-", 2, SYNTAX_EXPRESSION_SUBTRACT },
    { "==", 1, SYNTAX_EXPRESSION_EQUAL },
    { "!=", 1, SYNTAX_EXPRESSION_NOT_EQUAL },
    { "<", 1, SYNTAX_EXPRESSION_LESS },
    { "<=", 1, SYNTAX_EXPRESSION_LESS_EQUAL },
    { ">", 1, SYNTAX_EXPRESSION_GREATER },
    { ">=", 1, SYNTAX_EXPRESSION_GREATER_EQUAL },
  };

  SyntaxExpression* expression = parse_expression_unary(cursor);
  while (true) {
    size_t i = 0;
    while (i < countof(operators) && (operators[i].precedence < minimum || !peek(cursor, operators[i].text)))
      i++;
    if (i == countof(operators))
      return expression;
    SyntaxExpression* binary = calloc(1, sizeof(SyntaxExpression));
    binary->kind = operators[i].kind;
    binary->location = (*cursor)++->location;
    binary->left = expression;
    binary->right = parse_expression_binary(cursor, operators[i].precedence + 1);
    expression = binary;
  }
}

// binary
SyntaxExpression* parse_expression(Token** cursor) {
  return parse_expression_binary(cursor, 1);
}

SyntaxStatement* parse_statement(Token** cursor);

// '{' statement* '}'
SyntaxStatement* parse_statement_block(Token** cursor) {
  SyntaxStatement* block = calloc(1, sizeof(SyntaxStatement));
  block->kind = SYNTAX_STATEMENT_BLOCK;
  block->location = (*cursor)->location;
  expect(cursor, "{");
  while (!optional(cursor, "}"))
    append(&block->statements, parse_statement(cursor));
  return block;
}

// block
// 'if' '(' expression ')' block ('else' (block | if))?
// 'while' '(' expression ')' block
// 'break' ';'
// 'continue' ';'
// 'var' identifier ':' type '=' expression ';'
// 'return' expression? ';'
// expression ('=' expression)? ';'
SyntaxStatement* parse_statement(Token** cursor) {
  if (peek(cursor, "{"))
    return parse_statement_block(cursor);

  SyntaxStatement* statement = calloc(1, sizeof(SyntaxStatement));
  statement->location = (*cursor)->location;

  if (optional(cursor, "if")) {
    statement->kind = SYNTAX_STATEMENT_IF;
    expect(cursor, "(");
    statement->expression = parse_expression(cursor);
    expect(cursor, ")");
    statement->then = parse_statement_block(cursor);
    if (optional(cursor, "else"))
      statement->otherwise = peek(cursor, "if") ? parse_statement(cursor) : parse_statement_block(cursor);
    return statement;
  }

  if (optional(cursor, "while")) {
    statement->kind = SYNTAX_STATEMENT_WHILE;
    expect(cursor, "(");
    statement->expression = parse_expression(cursor);
    expect(cursor, ")");
    statement->then = parse_statement_block(cursor);
    return statement;
  }

  if (optional(cursor, "break")) {
    statement->kind = SYNTAX_STATEMENT_BREAK;
    expect(cursor, ";");
    return statement;
  }

  if (optional(cursor, "continue")) {
    statement->kind = SYNTAX_STATEMENT_CONTINUE;
    expect(cursor, ";");
    return statement;
  }

  if (optional(cursor, "var")) {
    statement->kind = SYNTAX_STATEMENT_VARIABLE;
    statement->variable = calloc(1, sizeof(SyntaxVariable));
    statement->variable->location = (*cursor)->location;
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
  parameter->location = (*cursor)->location;
  parameter->name = expect_identifier(cursor);
  expect(cursor, ":");
  parameter->type = parse_type(cursor);
  return parameter;
}

// 'fn' identifier ('<' identifier, '>')? '(' parameter,? ')' (':' type)? statement
static SyntaxFunction* parse_function(Token** cursor) {
  SyntaxFunction* function = calloc(1, sizeof(SyntaxFunction));

  expect(cursor, "fn");
  function->location = (*cursor)->location;
  function->name = expect_identifier(cursor);
  if (optional(cursor, "<")) {
    do {
      SyntaxTypeParameter* parameter = calloc(1, sizeof(SyntaxTypeParameter));
      parameter->location = (*cursor)->location;
      parameter->name = expect_identifier(cursor);
      append(&function->type_parameters, parameter);
    } while (optional(cursor, ","));
    expect(cursor, ">");
  }
  expect(cursor, "(");
  if (!optional(cursor, ")")) {
    do append(&function->parameters, parse_parameter(cursor));
    while (optional(cursor, ","));
    expect(cursor, ")");
  }
  if (optional(cursor, ":"))
    function->type = parse_type(cursor);
  function->body = parse_statement(cursor);

  return function;
}

// function*
SyntaxProgram* parse(TokenList tokens) {
  SyntaxProgram* program = calloc(1, sizeof(SyntaxProgram));

  Token** cursor = &tokens.items;
  while ((*cursor)->kind != TOKEN_EOF) {
    if (peek(cursor, "fn")) {
      append(&program->functions, parse_function(cursor));
    } else {
      error_at((*cursor)->location, "expected a function");
    }
  }

  return program;
}
