#include "checker.h"

#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "parser.h"
#include "util.h"

typedef struct Symbol Symbol;
typedef enum {
  SYMBOL_FUNCTION,
  SYMBOL_VARIABLE,
} SymbolKind;
struct Symbol {
  Symbol* next;
  SymbolKind kind;
  char* name;

  Function* function; // FUNCTION
  Variable* variable; // VARIABLE
};

typedef struct Scope Scope;
struct Scope {
  Scope* parent;
  Symbol* symbols;
};

static Scope* current_scope;
static Function* current_function;

static const char* type_name(Type* type) {
  switch (type->kind) {
  case TYPE_VOID:
    return "void";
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
  if (a->kind != b->kind) {
    return false;
  }
  switch (a->kind) {
  case TYPE_VOID:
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

// Coerce `expression` to type `target`, if it's not already.
// Wraps it with an EXPRESSION_CAST if necessary and trivial.
// Returns true if able to coerce or unnecessary, false otherwise.
static bool maybe_coerce(Expression** expression, Type* target) {
  Type* type = (*expression)->type;

  if (type_equals(type, target)) {
    return true;
  }

  if (target->kind == TYPE_INTEGER) {
    if ((*expression)->kind == EXPRESSION_INTEGER) {
      size_t bits = target->size * 8 - target->is_signed;
      if (bits >= 64 || (*expression)->integer >> bits == 0) {
        (*expression)->type = target;
        return true;
      }
    } else if (type->kind == TYPE_INTEGER) {
      if (target->size > type->size && (target->is_signed || !type->is_signed)) {
        Expression* cast = calloc(1, sizeof(Expression));
        cast->kind = EXPRESSION_CAST;
        cast->next = (*expression)->next;
        cast->operand = *expression;
        cast->type = target;
        *expression = cast;
        return true;
      }
    }
  }

  if (target->kind == TYPE_OPTIONAL) {
    if ((*expression)->kind == EXPRESSION_NULL) {
      (*expression)->type = target;
      return true;
    } else if (maybe_coerce(expression, target->base)) {
      Expression* cast = calloc(1, sizeof(Expression));
      cast->kind = EXPRESSION_CAST;
      cast->next = (*expression)->next;
      cast->operand = *expression;
      cast->type = target;
      *expression = cast;
      return true;
    }
  }

  return false;
}

static void scope_enter() {
  Scope* scope = calloc(1, sizeof(Scope));
  scope->parent = current_scope;
  current_scope = scope;
}

static void scope_leave() {
  current_scope = current_scope->parent;
}

static Symbol* symbol_find(char* name) {
  for (Scope* scope = current_scope; scope != nullptr; scope = scope->parent) {
    for (Symbol* s = scope->symbols; s != nullptr; s = s->next) {
      if (!strcmp(s->name, name)) {
        return s;
      }
    }
  }
  return nullptr;
}

static Symbol* symbol_declare(SymbolKind kind, char* name) {
  if (symbol_find(name) != nullptr) {
    error("'%s' is already declared", name);
  }

  Symbol* symbol = calloc(1, sizeof(Symbol));
  symbol->kind = kind;
  symbol->name = name;
  symbol->next = current_scope->symbols;
  current_scope->symbols = symbol;
  return symbol;
}

static Symbol* symbol_lookup(char* name) {
  Symbol* symbol = symbol_find(name);
  if (symbol == nullptr) {
    error("'%s' is not declared", name);
  }
  return symbol;
}

static size_t count_variables(Variable* variables) {
  size_t count = 0;
  for (Variable* v = variables; v != nullptr; v = v->next) {
    count++;
  }
  return count;
}

static size_t count_expressions(Expression* expressions) {
  size_t count = 0;
  for (Expression* e = expressions; e != nullptr; e = e->next) {
    count++;
  }
  return count;
}

static bool check_expression_addressable(Expression* expression) {
  switch (expression->kind) {
  case EXPRESSION_IDENTIFIER:
  case EXPRESSION_DEREFERENCE:
  case EXPRESSION_INDEX:
    return true;
  case EXPRESSION_NULL:
  case EXPRESSION_INTEGER:
  case EXPRESSION_STRING:
  case EXPRESSION_CAST:
  case EXPRESSION_LENGTH:
  case EXPRESSION_SYSCALL:
  case EXPRESSION_UNWRAP:
  case EXPRESSION_CALL:
  case EXPRESSION_NEGATE:
  case EXPRESSION_ADDRESS:
  case EXPRESSION_ADD:
  case EXPRESSION_SUBTRACT:
  case EXPRESSION_MULTIPLY:
  case EXPRESSION_DIVIDE:
    return false;
  }
  unreachable();
}

static void check_expression(Expression* expression) {
  switch (expression->kind) {
  case EXPRESSION_NULL:
    expression->type = calloc(1, sizeof(Type));
    expression->type->kind = TYPE_OPTIONAL;
    expression->type->size = 8;
    expression->type->base = calloc(1, sizeof(Type));
    expression->type->base->kind = TYPE_VOID;
    return;
  case EXPRESSION_INTEGER:
    expression->type = calloc(1, sizeof(Type));
    expression->type->kind = TYPE_INTEGER;
    expression->type->size = 8;
    expression->type->is_signed = true;
    return;
  case EXPRESSION_STRING:
    expression->type = calloc(1, sizeof(Type));
    expression->type->kind = TYPE_SLICE;
    expression->type->size = 16;
    expression->type->base = calloc(1, sizeof(Type));
    expression->type->base->kind = TYPE_INTEGER;
    expression->type->base->size = 1;
    return;
  case EXPRESSION_IDENTIFIER: {
    Symbol* symbol = symbol_lookup(expression->name);
    if (symbol->kind != SYMBOL_VARIABLE) {
      error("'%s' is not a variable", expression->name);
    }
    expression->variable = symbol->variable;
    expression->type = symbol->variable->type;
    return;
  }

  case EXPRESSION_CAST:
    check_expression(expression->operand);
    if (expression->operand->type->kind != TYPE_INTEGER || expression->type->kind != TYPE_INTEGER) {
      error("can't cast %s to %s", type_name(expression->operand->type), type_name(expression->type));
    }
    return;
  case EXPRESSION_LENGTH:
    check_expression(expression->operand);
    if (expression->operand->type->kind != TYPE_SLICE) {
      error("'@len' needs a slice, but got %s", type_name(expression->operand->type));
    }
    expression->type = calloc(1, sizeof(Type));
    expression->type->kind = TYPE_INTEGER;
    expression->type->size = 8;
    return;
  case EXPRESSION_SYSCALL: {
    size_t argument_count = 0;
    for (Expression* a = expression->arguments; a != nullptr; a = a->next) {
      if (++argument_count > 7) {
        error("'@syscall' takes at most 7 arguments, but got %zu", argument_count);
      }
      check_expression(a);
      if (a->type->kind != TYPE_INTEGER && a->type->kind != TYPE_POINTER) {
        error("'@syscall' arguments must be integers or pointers, but got %s", type_name(a->type));
      }
    }
    expression->type = calloc(1, sizeof(Type));
    expression->type->kind = TYPE_INTEGER;
    expression->type->size = 8;
    expression->type->is_signed = true;
    return;
  }

  case EXPRESSION_UNWRAP:
    check_expression(expression->operand);
    if (expression->operand->type->kind != TYPE_OPTIONAL) {
      error("'!' needs an optional, but got %s", type_name(expression->operand->type));
    }
    expression->type = expression->operand->type->base;
    return;
  case EXPRESSION_DEREFERENCE:
    check_expression(expression->operand);
    if (expression->operand->type->kind != TYPE_POINTER) {
      error("'.*' needs a pointer, but got %s", type_name(expression->operand->type));
    }
    expression->type = expression->operand->type->base;
    return;
  case EXPRESSION_INDEX:
    check_expression(expression->operand);
    if (expression->operand->type->kind != TYPE_SLICE) {
      error("'[]' needs a slice, but got %s", type_name(expression->operand->type));
    }
    check_expression(expression->index);
    if (expression->index->type->kind != TYPE_INTEGER) {
      error("slice index must be an integer, but got %s", type_name(expression->index->type));
    }
    expression->type = expression->operand->type->base;
    return;
  case EXPRESSION_CALL: {
    if (expression->callee->kind != EXPRESSION_IDENTIFIER) {
      error("only functions can be called");
    }

    Symbol* symbol = symbol_lookup(expression->callee->name);
    if (symbol->kind != SYMBOL_FUNCTION) {
      error("'%s' is not a function", expression->callee->name);
    }
    Function* function = symbol->function;

    size_t parameter_count = count_variables(function->parameters);
    size_t argument_count = count_expressions(expression->arguments);
    if (parameter_count != argument_count) {
      error("'%s' takes %zu arguments, but got %zu", function->name, parameter_count, argument_count);
    }

    Variable* parameter = function->parameters;
    Expression** argument = &expression->arguments;
    for (; *argument != nullptr; parameter = parameter->next, argument = &(*argument)->next) {
      check_expression(*argument);
      if (!maybe_coerce(argument, parameter->type)) {
        error("parameter '%s' of '%s' is %s, but the argument is %s",
          parameter->name, function->name, type_name(parameter->type), type_name((*argument)->type)
        );
      }
    }

    expression->function = function;
    expression->type = function->type;
    return;
  }

  case EXPRESSION_NEGATE:
    check_expression(expression->operand);
    if (expression->operand->type->kind != TYPE_INTEGER) {
      error("'-' needs an integer operand, but got %s", type_name(expression->operand->type));
    }
    expression->type = expression->operand->type;
    return;
  case EXPRESSION_ADDRESS:
    check_expression(expression->operand);
    if (!check_expression_addressable(expression->operand)) {
      error("can't take the address of this expression");
    }
    expression->type = calloc(1, sizeof(Type));
    expression->type->kind = TYPE_POINTER;
    expression->type->size = 8;
    expression->type->base = expression->operand->type;
    return;

  case EXPRESSION_ADD:
  case EXPRESSION_SUBTRACT:
  case EXPRESSION_MULTIPLY:
  case EXPRESSION_DIVIDE: {
    check_expression(expression->left);
    check_expression(expression->right);
    if (expression->left->type->kind != TYPE_INTEGER || expression->right->type->kind != TYPE_INTEGER) {
      error("binary expression needs integer operands, but got %s and %s",
        type_name(expression->left->type), type_name(expression->right->type)
      );
    }
    if (expression->left->kind == EXPRESSION_INTEGER) {
      maybe_coerce(&expression->left, expression->right->type);
    }
    if (!maybe_coerce(&expression->right, expression->left->type)) {
      maybe_coerce(&expression->left, expression->right->type);
    }
    if (!type_equals(expression->left->type, expression->right->type)) {
      error("binary expression needs compatible integer operands, but got %s and %s",
        type_name(expression->left->type), type_name(expression->right->type)
      );
    }
    expression->type = expression->left->type;
    return;
  }
  }
  unreachable();
}

static bool check_statement_terminates(Statement* statement) {
  switch (statement->kind) {
  case STATEMENT_BLOCK:
    for (Statement* s = statement->statements; s != nullptr; s = s->next) {
      if (check_statement_terminates(s)) {
        return true;
      }
    }
    return false;
  case STATEMENT_RETURN:
    return true;
  case STATEMENT_VARIABLE:
  case STATEMENT_ASSIGNMENT:
  case STATEMENT_EXPRESSION:
    return false;
  }
  unreachable();
}

static void check_statement(Statement* statement) {
  switch (statement->kind) {
  case STATEMENT_BLOCK:
    scope_enter();
    for (Statement* s = statement->statements; s != nullptr; s = s->next) {
      check_statement(s);
    }
    scope_leave();
    return;
  case STATEMENT_RETURN:
    if (statement->expression == nullptr) {
      if (current_function->type->kind != TYPE_VOID) {
        error("function '%s' returns %s, but this returns void",
          current_function->name, type_name(current_function->type)
        );
      }
    } else {
      check_expression(statement->expression);
      if (!maybe_coerce(&statement->expression, current_function->type)) {
        error("function '%s' returns %s, but this returns %s",
          current_function->name, type_name(current_function->type), type_name(statement->expression->type)
        );
      }
    }
    return;
  case STATEMENT_VARIABLE: {
    Variable* variable = statement->variable;
    check_expression(statement->expression);
    if (!maybe_coerce(&statement->expression, variable->type)) {
      error("variable '%s' is %s, but its initializer is %s",
        variable->name, type_name(variable->type), type_name(statement->expression->type)
      );
    }
    current_function->stack_size += align(variable->type->size, 8);
    variable->offset = -current_function->stack_size;
    symbol_declare(SYMBOL_VARIABLE, variable->name)->variable = variable;
    return;
  }
  case STATEMENT_ASSIGNMENT:
    check_expression(statement->target);
    if (!check_expression_addressable(statement->target)) {
      error("can't assign to this expression");
    }
    check_expression(statement->expression);
    if (!maybe_coerce(&statement->expression, statement->target->type)) {
      error("can't assign %s to %s",
        type_name(statement->expression->type), type_name(statement->target->type)
      );
    }
    return;
  case STATEMENT_EXPRESSION:
    check_expression(statement->expression);
    return;
  }
}

static void check_function(Function* function) {
  current_function = function;
  scope_enter();

  int64_t arguments_size = 0;
  for (Variable* p = function->parameters; p != nullptr; p = p->next) {
    arguments_size += align(p->type->size, 8);
  }
  function->return_offset = 16 + arguments_size;
  for (Variable* p = function->parameters; p != nullptr; p = p->next) {
    arguments_size -= align(p->type->size, 8);
    p->offset = 16 + arguments_size;
    symbol_declare(SYMBOL_VARIABLE, p->name)->variable = p;
  }

  check_statement(function->statement);
  if (function->type->kind != TYPE_VOID && !check_statement_terminates(function->statement)) {
    error("function '%s' doesn't return a value on every path", function->name);
  }

  scope_leave();
  current_function = nullptr;
}

Program* check(Program* program) {
  scope_enter();

  for (Function* f = program->functions; f != nullptr; f = f->next) {
    Symbol* symbol = symbol_declare(SYMBOL_FUNCTION, f->name);
    symbol->function = f;
  }
  for (Function* f = program->functions; f != nullptr; f = f->next) {
    check_function(f);
  }

  scope_leave();
  return program;
}
