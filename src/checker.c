#include "checker.h"

#include <stdckdint.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "util.h"

typedef struct Symbol Symbol;
typedef struct Scope Scope;
typedef struct Instance Instance;

typedef struct { Symbol* items; size_t count, capacity; } SymbolList;
typedef struct { Instance* items; size_t count, capacity; } InstanceList;

typedef enum {
  SYMBOL_FUNCTION,
  SYMBOL_VARIABLE,
  SYMBOL_TYPE,
} SymbolKind;
struct Symbol {
  SymbolKind kind;
  char* name;
  SyntaxFunction* function; // FUNCTION
  Variable* variable; // VARIABLE
  Type* type; // TYPE
};

struct Scope {
  Scope* parent;
  Function* function;
  bool in_loop;
  SymbolList symbols;
};

struct Instance {
  SyntaxFunction* syntax;
  TypeList type_arguments;
  Function* function;
};

static InstanceList instances;

static Symbol* symbol_find(Scope* scope, char* name) {
  for (; scope != nullptr; scope = scope->parent)
    for (size_t i = 0; i < scope->symbols.count; i++)
      if (!strcmp(scope->symbols.items[i].name, name))
        return &scope->symbols.items[i];
  return nullptr;
}

static Symbol* symbol_declare(Scope* scope, SymbolKind kind, char* name, Location location) {
  if (symbol_find(scope, name) != nullptr)
    error_at(location, "already declared");
  Symbol symbol = { .kind = kind, .name = name };
  append(&scope->symbols, symbol);
  return &scope->symbols.items[scope->symbols.count - 1];
}

static Symbol* symbol_lookup(Scope* scope, char* name, Location location) {
  Symbol* symbol = symbol_find(scope, name);
  if (symbol == nullptr)
    error_at(location, "not declared");
  return symbol;
}

static Type* type_new(TypeKind kind, size_t size, bool is_signed, Type* base) {
  Type* type = calloc(1, sizeof(Type));
  type->kind = kind;
  type->size = size;
  type->is_signed = is_signed;
  type->base = base;
  return type;
}

static const char* type_name(Type* type) {
  switch (type->kind) {
  case TYPE_VOID:
    return "void";
  case TYPE_BOOL:
    return "bool";
  case TYPE_INTEGER: {
    char* integer = calloc(22, sizeof(char));
    sprintf(integer, "%c%zu", type->is_signed ? 'i' : 'u', type->size * 8);
    return integer;
  }
  case TYPE_POINTER: {
    const char* base = type_name(type->base);
    char* name = calloc(strlen(base) + 2, sizeof(char));
    sprintf(name, "*%s", base);
    return name;
  }
  case TYPE_SLICE: {
    const char* base = type_name(type->base);
    char* name = calloc(strlen(base) + 3, sizeof(char));
    sprintf(name, "[]%s", base);
    return name;
  }
  case TYPE_OPTIONAL: {
    const char* base = type_name(type->base);
    char* name = calloc(strlen(base) + 2, sizeof(char));
    sprintf(name, "?%s", base);
    return name;
  }
  }
  unreachable();
}

static bool type_equals(Type* a, Type* b) {
  if (a->kind != b->kind)
    return false;
  switch (a->kind) {
  case TYPE_VOID:
  case TYPE_BOOL:
    return true;
  case TYPE_INTEGER:
    return a->size == b->size && a->is_signed == b->is_signed;
  case TYPE_POINTER:
  case TYPE_SLICE:
  case TYPE_OPTIONAL:
    return type_equals(a->base, b->base);
  }
  unreachable();
}

// Return true if an expression is addressable, false otherwise.
static bool is_addressable(Expression* expression) {
  return expression->kind == EXPRESSION_VARIABLE
    || expression->kind == EXPRESSION_DEREFERENCE
    || expression->kind == EXPRESSION_INDEX;
}

// Return true if an expression is an integer constant, false otherwise.
static bool is_constant(Expression* expression) {
  return expression->kind == EXPRESSION_INTEGER && expression->type->kind == TYPE_INTEGER;
}

// Return true if `value` is within the range of the integer type `type`, false otherwise.
static bool fits(int64_t value, Type* type) {
  if (type->size == 8)
    return type->is_signed || value >= 0;
  int64_t limit = INT64_C(1) << (type->size * 8 - type->is_signed);
  return (type->is_signed ? -limit : 0) <= value && value < limit;
}

// Replace an arithmetic expression of constants with its constant result.
static void fold(Expression* expression) {
  int64_t result;
  bool overflow;
  switch (expression->kind) {
  case EXPRESSION_NEGATE:
    overflow = ckd_sub(&result, 0, expression->operand->integer);
    break;
  case EXPRESSION_ADD:
    overflow = ckd_add(&result, expression->left->integer, expression->right->integer);
    break;
  case EXPRESSION_SUBTRACT:
    overflow = ckd_sub(&result, expression->left->integer, expression->right->integer);
    break;
  case EXPRESSION_MULTIPLY:
    overflow = ckd_mul(&result, expression->left->integer, expression->right->integer);
    break;
  case EXPRESSION_DIVIDE:
    if (expression->right->integer == 0)
      error_at(expression->syntax->location, "division by zero");
    overflow = expression->left->integer == INT64_MIN && expression->right->integer == -1;
    result = overflow ? 0 : expression->left->integer / expression->right->integer;
    break;
  default:
    unreachable();
  }
  if (overflow)
    error_at(expression->syntax->location, "constant expression overflows i64");
  expression->kind = EXPRESSION_INTEGER;
  expression->integer = result;
}

// Coerce `expression` to type `target`, if it's not already.
// Wraps it with a conversion if necessary and trivial.
// Returns true if able to coerce or unnecessary, false otherwise.
static bool coerce(Expression** expression, Type* target) {
  Type* type = (*expression)->type;

  if (type_equals(type, target))
    return true;

  if (target->kind == TYPE_INTEGER && type->kind == TYPE_INTEGER) {
    if (is_constant(*expression)) {
      if (fits((*expression)->integer, target)) {
        (*expression)->type = target;
        return true;
      }
    } else if (target->size > type->size && (target->is_signed || !type->is_signed)) {
      switch ((*expression)->kind) {
      case EXPRESSION_NEGATE:
        coerce(&(*expression)->operand, target);
        (*expression)->type = target;
        return true;
      case EXPRESSION_ADD:
      case EXPRESSION_SUBTRACT:
      case EXPRESSION_MULTIPLY:
      case EXPRESSION_DIVIDE:
        coerce(&(*expression)->left, target);
        coerce(&(*expression)->right, target);
        (*expression)->type = target;
        return true;
      default:
        Expression* conversion = calloc(1, sizeof(Expression));
        conversion->kind = EXPRESSION_CONVERT;
        conversion->type = target;
        conversion->operand = *expression;
        *expression = conversion;
        return true;
      }
    }
  }

  if (target->kind == TYPE_OPTIONAL) {
    if ((*expression)->kind == EXPRESSION_NULL) {
      (*expression)->type = target;
      return true;
    } else if (coerce(expression, target->base)) {
      Expression* conversion = calloc(1, sizeof(Expression));
      conversion->kind = EXPRESSION_WRAP;
      conversion->type = target;
      conversion->operand = *expression;
      *expression = conversion;
      return true;
    }
  }

  return false;
}

// Return true if a statement is guaranteed to return on every path, false otherwise.
static bool terminates(Statement* statement) {
  switch (statement->kind) {
  case STATEMENT_BLOCK:
    for (size_t i = 0; i < statement->statements.count; i++)
      if (terminates(statement->statements.items[i]))
        return true;
    return false;
  case STATEMENT_RETURN:
    return true;
  case STATEMENT_IF:
    return statement->otherwise != nullptr && terminates(statement->then) && terminates(statement->otherwise);
  case STATEMENT_VARIABLE:
  case STATEMENT_ASSIGNMENT:
  case STATEMENT_EXPRESSION:
  case STATEMENT_WHILE:
  case STATEMENT_BREAK:
  case STATEMENT_CONTINUE:
    return false;
  }
  unreachable();
}

static Type* check_type(Scope* scope, SyntaxType* syntax) {
  switch (syntax->kind) {
  case SYNTAX_TYPE_NAME: {
    Symbol* symbol = symbol_lookup(scope, syntax->name, syntax->location);
    if (symbol->kind != SYMBOL_TYPE)
      error_at(syntax->location, "not a type");
    return symbol->type;
  }
  case SYNTAX_TYPE_POINTER:
    return type_new(TYPE_POINTER, 8, false, check_type(scope, syntax->base));
  case SYNTAX_TYPE_SLICE:
    return type_new(TYPE_SLICE, 16, false, check_type(scope, syntax->base));
  case SYNTAX_TYPE_OPTIONAL: {
    Type* base = check_type(scope, syntax->base);
    return type_new(TYPE_OPTIONAL, 8 + base->size, false, base);
  }
  }
  unreachable();
}

static Expression* check_expression(Scope* scope, SyntaxExpression* syntax);

static ExpressionList check_expressions(Scope* scope, SyntaxExpressionList syntax) {
  ExpressionList expressions = {};
  for (size_t i = 0; i < syntax.count; i++)
    append(&expressions, check_expression(scope, syntax.items[i]));
  return expressions;
}

static void check_expression_binary(Scope* scope, Expression* expression) {
  expression->left = check_expression(scope, expression->syntax->left);
  expression->right = check_expression(scope, expression->syntax->right);
  if (expression->left->type->kind != TYPE_INTEGER || expression->right->type->kind != TYPE_INTEGER) {
    error_at(expression->syntax->location, "needs integer operands, but got %s and %s",
      type_name(expression->left->type), type_name(expression->right->type)
    );
  }
  if (is_constant(expression->left))
    coerce(&expression->left, expression->right->type);
  if (is_constant(expression->right))
    coerce(&expression->right, expression->left->type);
}

static void check_expression_arithmetic(Scope* scope, Expression* expression) {
  check_expression_binary(scope, expression);
  if (!coerce(&expression->right, expression->left->type))
    coerce(&expression->left, expression->right->type);
  if (!type_equals(expression->left->type, expression->right->type)) {
    error_at(expression->syntax->location, "needs compatible integer operands, but got %s and %s",
      type_name(expression->left->type), type_name(expression->right->type)
    );
  }
  expression->type = expression->left->type;
  if (is_constant(expression->left) && is_constant(expression->right))
    fold(expression);
}

static void check_expression_comparison(Scope* scope, Expression* expression) {
  SyntaxExpression* left = expression->syntax->left;
  SyntaxExpression* right = expression->syntax->right;
  bool equality = expression->kind == EXPRESSION_EQUAL || expression->kind == EXPRESSION_NOT_EQUAL;
  if (equality && (left->kind == SYNTAX_EXPRESSION_NULL || right->kind == SYNTAX_EXPRESSION_NULL)) {
    SyntaxExpression* operand = left->kind == SYNTAX_EXPRESSION_NULL ? right : left;
    Expression* tag = calloc(1, sizeof(Expression));
    tag->kind = EXPRESSION_TAG;
    tag->operand = check_expression(scope, operand);
    if (tag->operand->type->kind != TYPE_OPTIONAL)
      error_at(operand->location, "only optionals can be compared with null, but got %s", type_name(tag->operand->type));
    tag->type = symbol_find(scope, "u64")->type;
    Expression* zero = calloc(1, sizeof(Expression));
    zero->kind = EXPRESSION_INTEGER;
    zero->type = tag->type;
    expression->left = tag;
    expression->right = zero;
    expression->type = symbol_find(scope, "bool")->type;
    return;
  }

  check_expression_binary(scope, expression);
  if (!is_constant(expression->left) && !is_constant(expression->right))
    if (!coerce(&expression->right, expression->left->type))
      coerce(&expression->left, expression->right->type);
  if (!type_equals(expression->left->type, expression->right->type)) {
    error_at(expression->syntax->location, "needs compatible integer operands, but got %s and %s",
      type_name(expression->left->type), type_name(expression->right->type)
    );
  }
  expression->type = symbol_find(scope, "bool")->type;
}

static Function* check_function(Scope* scope, SyntaxFunction* syntax, SyntaxTypeList type_arguments);

static Expression* check_expression(Scope* scope, SyntaxExpression* syntax) {
  Expression* expression = calloc(1, sizeof(Expression));
  expression->syntax = syntax;

  switch (syntax->kind) {
  case SYNTAX_EXPRESSION_NULL:
    expression->kind = EXPRESSION_NULL;
    expression->type = type_new(TYPE_OPTIONAL, 8, false, type_new(TYPE_VOID, 0, false, nullptr));
    return expression;
  case SYNTAX_EXPRESSION_BOOLEAN:
    expression->kind = EXPRESSION_INTEGER;
    expression->integer = syntax->integer;
    expression->type = symbol_find(scope, "bool")->type;
    return expression;
  case SYNTAX_EXPRESSION_INTEGER:
    expression->kind = EXPRESSION_INTEGER;
    expression->integer = syntax->integer;
    expression->type = symbol_find(scope, "i64")->type;
    return expression;
  case SYNTAX_EXPRESSION_STRING:
    expression->kind = EXPRESSION_STRING;
    expression->string = syntax->string;
    expression->length = syntax->length;
    expression->type = type_new(TYPE_SLICE, 16, false, symbol_find(scope, "u8")->type);
    return expression;
  case SYNTAX_EXPRESSION_IDENTIFIER: {
    Symbol* symbol = symbol_lookup(scope, syntax->name, syntax->location);
    if (symbol->kind != SYMBOL_VARIABLE)
      error_at(syntax->location, "not a variable");
    expression->kind = EXPRESSION_VARIABLE;
    expression->variable = symbol->variable;
    expression->type = symbol->variable->type;
    return expression;
  }

  case SYNTAX_EXPRESSION_CAST:
    expression->kind = EXPRESSION_CONVERT;
    expression->type = check_type(scope, syntax->type);
    expression->operand = check_expression(scope, syntax->operand);
    if (expression->operand->type->kind != TYPE_INTEGER || expression->type->kind != TYPE_INTEGER)
      error_at(syntax->location, "can't cast %s to %s", type_name(expression->operand->type), type_name(expression->type));
    return expression;
  case SYNTAX_EXPRESSION_LENGTH:
    expression->kind = EXPRESSION_LENGTH;
    expression->operand = check_expression(scope, syntax->operand);
    if (expression->operand->type->kind != TYPE_SLICE)
      error_at(syntax->operand->location, "expected a slice, but got %s", type_name(expression->operand->type));
    expression->type = symbol_find(scope, "u64")->type;
    return expression;
  case SYNTAX_EXPRESSION_SIZE:
    expression->kind = EXPRESSION_INTEGER;
    expression->integer = check_type(scope, syntax->type)->size;
    expression->type = symbol_find(scope, "i64")->type;
    return expression;
  case SYNTAX_EXPRESSION_SLICE: {
    expression->kind = EXPRESSION_SLICE;
    expression->type = type_new(TYPE_SLICE, 16, false, check_type(scope, syntax->type));
    expression->arguments = check_expressions(scope, syntax->arguments);
    Expression* address = expression->arguments.items[0];
    Expression* length = expression->arguments.items[1];
    if (address->type->kind != TYPE_INTEGER)
      error_at(syntax->arguments.items[0]->location, "expected an integer, but got %s", type_name(address->type));
    if (length->type->kind != TYPE_INTEGER)
      error_at(syntax->arguments.items[1]->location, "expected an integer, but got %s", type_name(length->type));
    return expression;
  }
  case SYNTAX_EXPRESSION_SYSCALL: {
    expression->kind = EXPRESSION_SYSCALL;
    expression->arguments = check_expressions(scope, syntax->arguments);
    if (expression->arguments.count > 7)
      error_at(syntax->location, "takes at most 7 arguments, but got %zu", expression->arguments.count);
    for (size_t i = 0; i < expression->arguments.count; i++) {
      Expression* a = expression->arguments.items[i];
      if (a->type->kind != TYPE_INTEGER && a->type->kind != TYPE_POINTER)
        error_at(syntax->arguments.items[i]->location, "expected an integer or a pointer, but got %s", type_name(a->type));
    }
    expression->type = symbol_find(scope, "i64")->type;
    return expression;
  }

  case SYNTAX_EXPRESSION_UNWRAP:
    expression->kind = EXPRESSION_UNWRAP;
    expression->operand = check_expression(scope, syntax->operand);
    if (expression->operand->type->kind != TYPE_OPTIONAL)
      error_at(syntax->location, "needs an optional, but got %s", type_name(expression->operand->type));
    expression->type = expression->operand->type->base;
    return expression;
  case SYNTAX_EXPRESSION_TRY:
    expression->kind = EXPRESSION_TRY;
    expression->operand = check_expression(scope, syntax->operand);
    if (expression->operand->type->kind != TYPE_OPTIONAL)
      error_at(syntax->location, "needs an optional, but got %s", type_name(expression->operand->type));
    if (scope->function->type->kind != TYPE_OPTIONAL) {
      error_at(syntax->location, "needs the function to return an optional, but it returns %s",
        type_name(scope->function->type)
      );
    }
    expression->type = expression->operand->type->base;
    expression->function = scope->function;
    return expression;
  case SYNTAX_EXPRESSION_DEREFERENCE:
    expression->kind = EXPRESSION_DEREFERENCE;
    expression->operand = check_expression(scope, syntax->operand);
    if (expression->operand->type->kind != TYPE_POINTER)
      error_at(syntax->location, "needs a pointer, but got %s", type_name(expression->operand->type));
    expression->type = expression->operand->type->base;
    return expression;
  case SYNTAX_EXPRESSION_INDEX:
    expression->kind = EXPRESSION_INDEX;
    expression->operand = check_expression(scope, syntax->operand);
    if (expression->operand->type->kind != TYPE_SLICE)
      error_at(syntax->location, "needs a slice, but got %s", type_name(expression->operand->type));
    expression->index = check_expression(scope, syntax->index);
    if (expression->index->type->kind != TYPE_INTEGER)
      error_at(syntax->index->location, "expected an integer, but got %s", type_name(expression->index->type));
    expression->type = expression->operand->type->base;
    return expression;
  case SYNTAX_EXPRESSION_CALL: {
    expression->kind = EXPRESSION_CALL;
    if (syntax->operand->kind != SYNTAX_EXPRESSION_IDENTIFIER)
      error_at(syntax->operand->location, "not a function");

    char* name = syntax->operand->name;
    Symbol* symbol = symbol_lookup(scope, name, syntax->operand->location);
    if (symbol->kind != SYMBOL_FUNCTION)
      error_at(syntax->operand->location, "not a function");
    if (symbol->function->type_parameters.count != syntax->type_arguments.count)
      error_at(syntax->location, "expected %zu type arguments, but got %zu", symbol->function->type_parameters.count, syntax->type_arguments.count);

    Function* function = check_function(scope, symbol->function, syntax->type_arguments);
    expression->arguments = check_expressions(scope, syntax->arguments);
    size_t parameter_count = function->parameters.count;
    size_t argument_count = expression->arguments.count;
    if (parameter_count != argument_count)
      error_at(syntax->location, "expected %zu arguments, but got %zu", parameter_count, argument_count);
    for (size_t i = 0; i < argument_count; i++) {
      Variable* parameter = function->parameters.items[i];
      Expression** argument = &expression->arguments.items[i];
      if (!coerce(argument, parameter->type)) {
        error_at(syntax->arguments.items[i]->location, "expected %s, but got %s",
          type_name(parameter->type), type_name((*argument)->type)
        );
      }
    }

    expression->function = function;
    expression->type = function->type;
    return expression;
  }

  case SYNTAX_EXPRESSION_NEGATE:
    expression->kind = EXPRESSION_NEGATE;
    expression->operand = check_expression(scope, syntax->operand);
    if (expression->operand->type->kind != TYPE_INTEGER)
      error_at(syntax->location, "needs an integer, but got %s", type_name(expression->operand->type));
    expression->type = expression->operand->type;
    if (is_constant(expression->operand))
      fold(expression);
    return expression;
  case SYNTAX_EXPRESSION_ADDRESS:
    expression->kind = EXPRESSION_ADDRESS;
    expression->operand = check_expression(scope, syntax->operand);
    if (!is_addressable(expression->operand))
      error_at(syntax->operand->location, "can't take the address of this expression");
    expression->type = type_new(TYPE_POINTER, 8, false, expression->operand->type);
    return expression;

  case SYNTAX_EXPRESSION_ADD:
    expression->kind = EXPRESSION_ADD;
    check_expression_arithmetic(scope, expression);
    return expression;
  case SYNTAX_EXPRESSION_SUBTRACT:
    expression->kind = EXPRESSION_SUBTRACT;
    check_expression_arithmetic(scope, expression);
    return expression;
  case SYNTAX_EXPRESSION_MULTIPLY:
    expression->kind = EXPRESSION_MULTIPLY;
    check_expression_arithmetic(scope, expression);
    return expression;
  case SYNTAX_EXPRESSION_DIVIDE:
    expression->kind = EXPRESSION_DIVIDE;
    check_expression_arithmetic(scope, expression);
    return expression;

  case SYNTAX_EXPRESSION_EQUAL:
    expression->kind = EXPRESSION_EQUAL;
    check_expression_comparison(scope, expression);
    return expression;
  case SYNTAX_EXPRESSION_NOT_EQUAL:
    expression->kind = EXPRESSION_NOT_EQUAL;
    check_expression_comparison(scope, expression);
    return expression;
  case SYNTAX_EXPRESSION_LESS:
    expression->kind = EXPRESSION_LESS;
    check_expression_comparison(scope, expression);
    return expression;
  case SYNTAX_EXPRESSION_LESS_EQUAL:
    expression->kind = EXPRESSION_LESS_EQUAL;
    check_expression_comparison(scope, expression);
    return expression;
  case SYNTAX_EXPRESSION_GREATER:
    expression->kind = EXPRESSION_GREATER;
    check_expression_comparison(scope, expression);
    return expression;
  case SYNTAX_EXPRESSION_GREATER_EQUAL:
    expression->kind = EXPRESSION_GREATER_EQUAL;
    check_expression_comparison(scope, expression);
    return expression;
  }
  unreachable();
}

static Statement* check_statement(Scope* scope, SyntaxStatement* syntax) {
  Statement* statement = calloc(1, sizeof(Statement));
  statement->syntax = syntax;

  switch (syntax->kind) {
  case SYNTAX_STATEMENT_BLOCK: {
    statement->kind = STATEMENT_BLOCK;
    Scope new_scope = { .parent = scope, .function = scope->function, .in_loop = scope->in_loop };
    for (size_t i = 0; i < syntax->statements.count; i++)
      append(&statement->statements, check_statement(&new_scope, syntax->statements.items[i]));
    return statement;
  }
  case SYNTAX_STATEMENT_VARIABLE: {
    statement->kind = STATEMENT_VARIABLE;
    Variable* variable = calloc(1, sizeof(Variable));
    variable->syntax = syntax->variable;
    variable->type = check_type(scope, syntax->variable->type);
    statement->variable = variable;
    statement->expression = check_expression(scope, syntax->expression);
    if (!coerce(&statement->expression, variable->type)) {
      error_at(syntax->expression->location, "expected %s, but got %s",
        type_name(variable->type), type_name(statement->expression->type)
      );
    }
    symbol_declare(scope, SYMBOL_VARIABLE, syntax->variable->name, syntax->variable->location)->variable = variable;
    append(&scope->function->locals, variable);
    return statement;
  }
  case SYNTAX_STATEMENT_ASSIGNMENT:
    statement->kind = STATEMENT_ASSIGNMENT;
    statement->target = check_expression(scope, syntax->target);
    if (!is_addressable(statement->target))
      error_at(syntax->target->location, "can't assign to this expression");
    statement->expression = check_expression(scope, syntax->expression);
    if (!coerce(&statement->expression, statement->target->type)) {
      error_at(syntax->expression->location, "expected %s, but got %s",
        type_name(statement->target->type), type_name(statement->expression->type)
      );
    }
    return statement;
  case SYNTAX_STATEMENT_RETURN:
    statement->kind = STATEMENT_RETURN;
    if (syntax->expression == nullptr) {
      if (scope->function->type->kind != TYPE_VOID) {
        error_at(syntax->location, "missing a value of type %s", type_name(scope->function->type));
      }
    } else {
      statement->expression = check_expression(scope, syntax->expression);
      if (!coerce(&statement->expression, scope->function->type)) {
        error_at(syntax->expression->location, "expected %s, but got %s",
          type_name(scope->function->type), type_name(statement->expression->type)
        );
      }
    }
    return statement;
  case SYNTAX_STATEMENT_EXPRESSION:
    statement->kind = STATEMENT_EXPRESSION;
    statement->expression = check_expression(scope, syntax->expression);
    return statement;
  case SYNTAX_STATEMENT_IF:
    statement->kind = STATEMENT_IF;
    statement->expression = check_expression(scope, syntax->expression);
    if (statement->expression->type->kind != TYPE_BOOL)
      error_at(syntax->expression->location, "expected bool, but got %s", type_name(statement->expression->type));
    statement->then = check_statement(scope, syntax->then);
    if (syntax->otherwise != nullptr)
      statement->otherwise = check_statement(scope, syntax->otherwise);
    return statement;
  case SYNTAX_STATEMENT_WHILE: {
    statement->kind = STATEMENT_WHILE;
    statement->expression = check_expression(scope, syntax->expression);
    if (statement->expression->type->kind != TYPE_BOOL)
      error_at(syntax->expression->location, "expected bool, but got %s", type_name(statement->expression->type));
    Scope new_scope = { .parent = scope, .function = scope->function, .in_loop = true };
    statement->then = check_statement(&new_scope, syntax->then);
    return statement;
  }
  case SYNTAX_STATEMENT_BREAK:
    statement->kind = STATEMENT_BREAK;
    if (!scope->in_loop)
      error_at(syntax->location, "only allowed inside a loop");
    return statement;
  case SYNTAX_STATEMENT_CONTINUE:
    statement->kind = STATEMENT_CONTINUE;
    if (!scope->in_loop)
      error_at(syntax->location, "only allowed inside a loop");
    return statement;
  }
  unreachable();
}

static Function* check_function(Scope* scope, SyntaxFunction* syntax, SyntaxTypeList type_arguments) {
  // Resolve type arguments
  TypeList arguments = {};
  for (size_t i = 0; i < type_arguments.count; i++)
    append(&arguments, check_type(scope, type_arguments.items[i]));

  // See if there's already an instance for this specification
  for (size_t i = 0; i < instances.count; i++) {
    Instance* instance = &instances.items[i];
    if (instance->syntax != syntax)
      continue;
    bool equal = true;
    for (size_t j = 0; j < arguments.count; j++) {
      if (!type_equals(instance->type_arguments.items[j], arguments.items[j])) {
        equal = false;
        break;
      }
    }
    if (equal)
      return instance->function;
  }

  Function* function = calloc(1, sizeof(Function));
  function->syntax = syntax;
  if (arguments.count == 0) {
    function->name = syntax->name;
  } else {
    function->name = calloc(strlen(syntax->name) + 22, sizeof(char));
    sprintf(function->name, "%s.%zu", syntax->name, instances.count);
  }

  // Create the new instance under the global scope, not the caller's
  Scope* global_scope = scope;
  while (global_scope->parent != nullptr)
    global_scope = global_scope->parent;
  Scope new_scope = { .parent = global_scope, .function = function };

  for (size_t i = 0; i < arguments.count; i++)
    symbol_declare(&new_scope, SYMBOL_TYPE, syntax->type_parameters.items[i]->name, syntax->type_parameters.items[i]->location)->type = arguments.items[i];
  if (syntax->type == nullptr)
    function->type = type_new(TYPE_VOID, 0, false, nullptr);
  else
    function->type = check_type(&new_scope, syntax->type);
  for (size_t i = 0; i < syntax->parameters.count; i++) {
    Variable* parameter = calloc(1, sizeof(Variable));
    parameter->syntax = syntax->parameters.items[i];
    parameter->type = check_type(&new_scope, parameter->syntax->type);
    symbol_declare(&new_scope, SYMBOL_VARIABLE, parameter->syntax->name, parameter->syntax->location)->variable = parameter;
    append(&function->parameters, parameter);
  }

  // Add it to the cache before checking the body, so recursive calls find it.
  append(&instances, ((Instance) { syntax, arguments, function }));

  function->body = check_statement(&new_scope, syntax->body);
  if (function->type->kind != TYPE_VOID && !terminates(function->body))
    error_at(syntax->location, "doesn't return a value on every path");

  return function;
}

Program* check(SyntaxProgram* syntax) {
  Scope scope = {};

  symbol_declare(&scope, SYMBOL_TYPE, "u8", (Location) {})->type = type_new(TYPE_INTEGER, 1, false, nullptr);
  symbol_declare(&scope, SYMBOL_TYPE, "i8", (Location) {})->type = type_new(TYPE_INTEGER, 1, true, nullptr);
  symbol_declare(&scope, SYMBOL_TYPE, "u16", (Location) {})->type = type_new(TYPE_INTEGER, 2, false, nullptr);
  symbol_declare(&scope, SYMBOL_TYPE, "i16", (Location) {})->type = type_new(TYPE_INTEGER, 2, true, nullptr);
  symbol_declare(&scope, SYMBOL_TYPE, "u32", (Location) {})->type = type_new(TYPE_INTEGER, 4, false, nullptr);
  symbol_declare(&scope, SYMBOL_TYPE, "i32", (Location) {})->type = type_new(TYPE_INTEGER, 4, true, nullptr);
  symbol_declare(&scope, SYMBOL_TYPE, "u64", (Location) {})->type = type_new(TYPE_INTEGER, 8, false, nullptr);
  symbol_declare(&scope, SYMBOL_TYPE, "i64", (Location) {})->type = type_new(TYPE_INTEGER, 8, true, nullptr);
  symbol_declare(&scope, SYMBOL_TYPE, "bool", (Location) {})->type = type_new(TYPE_BOOL, 1, false, nullptr);

  for (size_t i = 0; i < syntax->functions.count; i++) {
    SyntaxFunction* function = syntax->functions.items[i];
    symbol_declare(&scope, SYMBOL_FUNCTION, function->name, function->location)->function = function;
  }

  for (size_t i = 0; i < syntax->functions.count; i++) {
    SyntaxFunction* function = syntax->functions.items[i];
    if (function->type_parameters.count == 0)
      check_function(&scope, function, (SyntaxTypeList) {});
  }

  Program* program = calloc(1, sizeof(Program));
  for (size_t i = 0; i < instances.count; i++)
    append(&program->functions, instances.items[i].function);
  return program;
}
