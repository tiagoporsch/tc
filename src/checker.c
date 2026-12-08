#include "checker.h"

#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "util.h"

typedef struct Symbol Symbol;
typedef enum {
  SYMBOL_FUNCTION,
  SYMBOL_VARIABLE,
  SYMBOL_TYPE,
} SymbolKind;
struct Symbol {
  Symbol* next;
  SymbolKind kind;
  char* name;

  SyntaxFunction* function; // FUNCTION
  CheckedVariable* variable; // VARIABLE
  CheckedType* type; // TYPE
};

typedef struct Scope Scope;
struct Scope {
  Scope* parent;
  Symbol* symbols;
};

typedef struct Instance Instance;
struct Instance {
  Instance* next;
  SyntaxFunction* syntax;
  CheckedType** type_arguments;
  CheckedFunction* function;
};

static Scope* scope_global;
static Scope* scope_current;
static CheckedFunction* function_current;

static Instance* instances;
static size_t instance_count;

static Symbol* symbol_find(char* name) {
  for (Scope* scope = scope_current; scope != nullptr; scope = scope->parent) {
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
  symbol->next = scope_current->symbols;
  scope_current->symbols = symbol;
  return symbol;
}

static Symbol* symbol_lookup(char* name) {
  Symbol* symbol = symbol_find(name);
  if (symbol == nullptr) {
    error("'%s' is not declared", name);
  }
  return symbol;
}

static void scope_enter() {
  Scope* scope = calloc(1, sizeof(Scope));
  scope->parent = scope_current;
  scope_current = scope;
}

static void scope_leave() {
  scope_current = scope_current->parent;
}

static CheckedType* type_new(CheckedTypeKind kind, size_t size, CheckedType* base) {
  CheckedType* type = calloc(1, sizeof(CheckedType));
  type->kind = kind;
  type->size = size;
  type->base = base;
  return type;
}

static const char* type_name(CheckedType* type) {
  switch (type->kind) {
  case CHECKED_TYPE_VOID:
    return "void";
  case CHECKED_TYPE_INTEGER: {
    char* integer = calloc(22, sizeof(char));
    sprintf(integer, "%c%zu", type->is_signed ? 'i' : 'u', type->size * 8);
    return integer;
  }
  case CHECKED_TYPE_POINTER: {
    const char* base = type_name(type->base);
    char* name = calloc(strlen(base) + 2, sizeof(char));
    sprintf(name, "*%s", base);
    return name;
  }
  case CHECKED_TYPE_SLICE: {
    const char* base = type_name(type->base);
    char* name = calloc(strlen(base) + 3, sizeof(char));
    sprintf(name, "[]%s", base);
    return name;
  }
  case CHECKED_TYPE_OPTIONAL: {
    const char* base = type_name(type->base);
    char* name = calloc(strlen(base) + 2, sizeof(char));
    sprintf(name, "?%s", base);
    return name;
  }
  }
  unreachable();
}

static bool type_equals(CheckedType* a, CheckedType* b) {
  if (a->kind != b->kind) {
    return false;
  }
  switch (a->kind) {
  case CHECKED_TYPE_VOID:
    return true;
  case CHECKED_TYPE_INTEGER:
    return a->size == b->size && a->is_signed == b->is_signed;
  case CHECKED_TYPE_POINTER:
  case CHECKED_TYPE_SLICE:
  case CHECKED_TYPE_OPTIONAL:
    return type_equals(a->base, b->base);
  }
  unreachable();
}

static size_t count_types(SyntaxType* types) {
  size_t count = 0;
  for (SyntaxType* t = types; t != nullptr; t = t->next) {
    count++;
  }
  return count;
}

static size_t count_type_parameters(SyntaxTypeParameter* type_parameters) {
  size_t count = 0;
  for (SyntaxTypeParameter* p = type_parameters; p != nullptr; p = p->next) {
    count++;
  }
  return count;
}

static size_t count_variables(CheckedVariable* variables) {
  size_t count = 0;
  for (CheckedVariable* v = variables; v != nullptr; v = v->next) {
    count++;
  }
  return count;
}

static size_t count_expressions(CheckedExpression* expressions) {
  size_t count = 0;
  for (CheckedExpression* e = expressions; e != nullptr; e = e->next) {
    count++;
  }
  return count;
}

// Return true if an expression is addressable, false otherwise.
static bool addressable(CheckedExpression* expression) {
  return expression->kind == CHECKED_EXPRESSION_VARIABLE
    || expression->kind == CHECKED_EXPRESSION_DEREFERENCE
    || expression->kind == CHECKED_EXPRESSION_INDEX;
}

// Coerce `expression` to type `target`, if it's not already.
// Wraps it with a conversion if necessary and trivial.
// Returns true if able to coerce or unnecessary, false otherwise.
static bool coerce(CheckedExpression** expression, CheckedType* target) {
  CheckedType* type = (*expression)->type;

  if (type_equals(type, target)) {
    return true;
  }

  if (target->kind == CHECKED_TYPE_INTEGER) {
    if ((*expression)->kind == CHECKED_EXPRESSION_INTEGER) {
      size_t bits = target->size * 8 - target->is_signed;
      if (bits >= 64 || (*expression)->integer >> bits == 0) {
        (*expression)->type = target;
        return true;
      }
    } else if (type->kind == CHECKED_TYPE_INTEGER) {
      if (target->size > type->size && (target->is_signed || !type->is_signed)) {
        CheckedExpression* conversion = calloc(1, sizeof(CheckedExpression));
        conversion->kind = CHECKED_EXPRESSION_CONVERT;
        conversion->type = target;
        conversion->next = (*expression)->next;
        conversion->operand = *expression;
        *expression = conversion;
        return true;
      }
    }
  }

  if (target->kind == CHECKED_TYPE_OPTIONAL) {
    if ((*expression)->kind == CHECKED_EXPRESSION_NULL) {
      (*expression)->type = target;
      return true;
    } else if (coerce(expression, target->base)) {
      CheckedExpression* conversion = calloc(1, sizeof(CheckedExpression));
      conversion->kind = CHECKED_EXPRESSION_WRAP;
      conversion->type = target;
      conversion->next = (*expression)->next;
      conversion->operand = *expression;
      *expression = conversion;
      return true;
    }
  }

  return false;
}

// Return true if a statement is guaranteed to return on every path, false otherwise.
static bool terminates(CheckedStatement* statement) {
  switch (statement->kind) {
  case CHECKED_STATEMENT_BLOCK:
    for (CheckedStatement* s = statement->statements; s != nullptr; s = s->next) {
      if (terminates(s)) {
        return true;
      }
    }
    return false;
  case CHECKED_STATEMENT_RETURN:
    return true;
  case CHECKED_STATEMENT_VARIABLE:
  case CHECKED_STATEMENT_ASSIGNMENT:
  case CHECKED_STATEMENT_EXPRESSION:
    return false;
  }
  unreachable();
}

static CheckedType* check_type(SyntaxType* syntax) {
  switch (syntax->kind) {
  case SYNTAX_TYPE_NAME: {
    Symbol* symbol = symbol_lookup(syntax->name);
    if (symbol->kind != SYMBOL_TYPE) {
      error("'%s' is not a type", syntax->name);
    }
    return symbol->type;
  }
  case SYNTAX_TYPE_POINTER:
    return type_new(CHECKED_TYPE_POINTER, 8, check_type(syntax->base));
  case SYNTAX_TYPE_SLICE:
    return type_new(CHECKED_TYPE_SLICE, 16, check_type(syntax->base));
  case SYNTAX_TYPE_OPTIONAL: {
    CheckedType* base = check_type(syntax->base);
    return type_new(CHECKED_TYPE_OPTIONAL, 8 + base->size, base);
  }
  }
  unreachable();
}

static CheckedExpression* check_expression(SyntaxExpression* syntax);

static CheckedExpression* check_expressions(SyntaxExpression* syntax) {
  CheckedExpression head = {}, *tail = &head;
  for (SyntaxExpression* e = syntax; e != nullptr; e = e->next) {
    tail = tail->next = check_expression(e);
  }
  return head.next;
}

static void check_expression_binary(CheckedExpression* expression) {
  expression->left = check_expression(expression->syntax->left);
  expression->right = check_expression(expression->syntax->right);
  if (expression->left->type->kind != CHECKED_TYPE_INTEGER || expression->right->type->kind != CHECKED_TYPE_INTEGER) {
    error("binary expression needs integer operands, but got %s and %s",
      type_name(expression->left->type), type_name(expression->right->type)
    );
  }
  if (expression->left->kind == CHECKED_EXPRESSION_INTEGER) {
    coerce(&expression->left, expression->right->type);
  }
  if (!coerce(&expression->right, expression->left->type)) {
    coerce(&expression->left, expression->right->type);
  }
  if (!type_equals(expression->left->type, expression->right->type)) {
    error("binary expression needs compatible integer operands, but got %s and %s",
      type_name(expression->left->type), type_name(expression->right->type)
    );
  }
  expression->type = expression->left->type;
}

static CheckedFunction* check_function(SyntaxFunction* syntax, SyntaxType* type_arguments);

static CheckedExpression* check_expression(SyntaxExpression* syntax) {
  CheckedExpression* expression = calloc(1, sizeof(CheckedExpression));
  expression->syntax = syntax;

  switch (syntax->kind) {
  case SYNTAX_EXPRESSION_NULL:
    expression->kind = CHECKED_EXPRESSION_NULL;
    expression->type = type_new(CHECKED_TYPE_OPTIONAL, 8, type_new(CHECKED_TYPE_VOID, 0, nullptr));
    return expression;
  case SYNTAX_EXPRESSION_INTEGER:
    expression->kind = CHECKED_EXPRESSION_INTEGER;
    expression->integer = syntax->integer;
    expression->type = symbol_lookup("i64")->type;
    return expression;
  case SYNTAX_EXPRESSION_STRING:
    expression->kind = CHECKED_EXPRESSION_STRING;
    expression->string = syntax->string;
    expression->length = syntax->length;
    expression->type = type_new(CHECKED_TYPE_SLICE, 16, symbol_lookup("u8")->type);
    return expression;
  case SYNTAX_EXPRESSION_IDENTIFIER: {
    Symbol* symbol = symbol_lookup(syntax->name);
    if (symbol->kind != SYMBOL_VARIABLE) {
      error("'%s' is not a variable", syntax->name);
    }
    expression->kind = CHECKED_EXPRESSION_VARIABLE;
    expression->variable = symbol->variable;
    expression->type = symbol->variable->type;
    return expression;
  }

  case SYNTAX_EXPRESSION_CAST:
    expression->kind = CHECKED_EXPRESSION_CONVERT;
    expression->type = check_type(syntax->type);
    expression->operand = check_expression(syntax->operand);
    if (expression->operand->type->kind != CHECKED_TYPE_INTEGER || expression->type->kind != CHECKED_TYPE_INTEGER) {
      error("can't cast %s to %s", type_name(expression->operand->type), type_name(expression->type));
    }
    return expression;
  case SYNTAX_EXPRESSION_LENGTH:
    expression->kind = CHECKED_EXPRESSION_LENGTH;
    expression->operand = check_expression(syntax->operand);
    if (expression->operand->type->kind != CHECKED_TYPE_SLICE) {
      error("'@len' needs a slice, but got %s", type_name(expression->operand->type));
    }
    expression->type = symbol_lookup("u64")->type;
    return expression;
  case SYNTAX_EXPRESSION_SIZE:
    expression->kind = CHECKED_EXPRESSION_INTEGER;
    expression->integer = check_type(syntax->type)->size;
    expression->type = symbol_lookup("u64")->type;
    return expression;
  case SYNTAX_EXPRESSION_SLICE: {
    expression->kind = CHECKED_EXPRESSION_SLICE;
    expression->type = type_new(CHECKED_TYPE_SLICE, 16, check_type(syntax->type));
    expression->arguments = check_expressions(syntax->arguments);
    CheckedExpression* address = expression->arguments;
    CheckedExpression* length = address->next;
    if (address->type->kind != CHECKED_TYPE_INTEGER) {
      error("'@slice' needs an integer address, but got %s", type_name(address->type));
    }
    if (length->type->kind != CHECKED_TYPE_INTEGER) {
      error("'@slice' needs an integer length, but got %s", type_name(length->type));
    }
    return expression;
  }
  case SYNTAX_EXPRESSION_SYSCALL: {
    expression->kind = CHECKED_EXPRESSION_SYSCALL;
    expression->arguments = check_expressions(syntax->arguments);
    size_t argument_count = 0;
    for (CheckedExpression* a = expression->arguments; a != nullptr; a = a->next) {
      if (++argument_count > 7) {
        error("'@syscall' takes at most 7 arguments, but got %zu", argument_count);
      }
      if (a->type->kind != CHECKED_TYPE_INTEGER && a->type->kind != CHECKED_TYPE_POINTER) {
        error("'@syscall' arguments must be integers or pointers, but got %s", type_name(a->type));
      }
    }
    expression->type = symbol_lookup("i64")->type;
    return expression;
  }

  case SYNTAX_EXPRESSION_UNWRAP:
    expression->kind = CHECKED_EXPRESSION_UNWRAP;
    expression->operand = check_expression(syntax->operand);
    if (expression->operand->type->kind != CHECKED_TYPE_OPTIONAL) {
      error("'!' needs an optional, but got %s", type_name(expression->operand->type));
    }
    expression->type = expression->operand->type->base;
    return expression;
  case SYNTAX_EXPRESSION_DEREFERENCE:
    expression->kind = CHECKED_EXPRESSION_DEREFERENCE;
    expression->operand = check_expression(syntax->operand);
    if (expression->operand->type->kind != CHECKED_TYPE_POINTER) {
      error("'.*' needs a pointer, but got %s", type_name(expression->operand->type));
    }
    expression->type = expression->operand->type->base;
    return expression;
  case SYNTAX_EXPRESSION_INDEX:
    expression->kind = CHECKED_EXPRESSION_INDEX;
    expression->operand = check_expression(syntax->operand);
    if (expression->operand->type->kind != CHECKED_TYPE_SLICE) {
      error("'[]' needs a slice, but got %s", type_name(expression->operand->type));
    }
    expression->index = check_expression(syntax->index);
    if (expression->index->type->kind != CHECKED_TYPE_INTEGER) {
      error("slice index must be an integer, but got %s", type_name(expression->index->type));
    }
    expression->type = expression->operand->type->base;
    return expression;
  case SYNTAX_EXPRESSION_CALL: {
    expression->kind = CHECKED_EXPRESSION_CALL;
    if (syntax->callee->kind != SYNTAX_EXPRESSION_IDENTIFIER) {
      error("only functions can be called");
    }
    char* name = syntax->callee->name;
    Symbol* symbol = symbol_lookup(name);
    if (symbol->kind != SYMBOL_FUNCTION) {
      error("'%s' is not a function", name);
    }

    size_t type_parameter_count = count_type_parameters(symbol->function->type_parameters);
    size_t type_argument_count = count_types(syntax->type_arguments);
    if (type_parameter_count != type_argument_count) {
      error("'%s' takes %zu type arguments, but got %zu", name, type_parameter_count, type_argument_count);
    }
    CheckedFunction* function = check_function(symbol->function, syntax->type_arguments);

    expression->arguments = check_expressions(syntax->arguments);
    size_t parameter_count = count_variables(function->parameters);
    size_t argument_count = count_expressions(expression->arguments);
    if (parameter_count != argument_count) {
      error("'%s' takes %zu arguments, but got %zu", name, parameter_count, argument_count);
    }
    CheckedVariable* parameter = function->parameters;
    CheckedExpression** argument = &expression->arguments;
    for (; *argument != nullptr; parameter = parameter->next, argument = &(*argument)->next) {
      if (!coerce(argument, parameter->type)) {
        error("parameter '%s' of '%s' is %s, but the argument is %s",
          parameter->syntax->name, name, type_name(parameter->type), type_name((*argument)->type)
        );
      }
    }

    expression->function = function;
    expression->type = function->type;
    return expression;
  }

  case SYNTAX_EXPRESSION_NEGATE:
    expression->kind = CHECKED_EXPRESSION_NEGATE;
    expression->operand = check_expression(syntax->operand);
    if (expression->operand->type->kind != CHECKED_TYPE_INTEGER) {
      error("'-' needs an integer operand, but got %s", type_name(expression->operand->type));
    }
    expression->type = expression->operand->type;
    return expression;
  case SYNTAX_EXPRESSION_ADDRESS:
    expression->kind = CHECKED_EXPRESSION_ADDRESS;
    expression->operand = check_expression(syntax->operand);
    if (!addressable(expression->operand)) {
      error("can't take the address of this expression");
    }
    expression->type = type_new(CHECKED_TYPE_POINTER, 8, expression->operand->type);
    return expression;

  case SYNTAX_EXPRESSION_ADD:
    expression->kind = CHECKED_EXPRESSION_ADD;
    check_expression_binary(expression);
    return expression;
  case SYNTAX_EXPRESSION_SUBTRACT:
    expression->kind = CHECKED_EXPRESSION_SUBTRACT;
    check_expression_binary(expression);
    return expression;
  case SYNTAX_EXPRESSION_MULTIPLY:
    expression->kind = CHECKED_EXPRESSION_MULTIPLY;
    check_expression_binary(expression);
    return expression;
  case SYNTAX_EXPRESSION_DIVIDE:
    expression->kind = CHECKED_EXPRESSION_DIVIDE;
    check_expression_binary(expression);
    return expression;
  }
  unreachable();
}

static CheckedStatement* check_statement(SyntaxStatement* syntax) {
  CheckedStatement* statement = calloc(1, sizeof(CheckedStatement));
  statement->syntax = syntax;

  switch (syntax->kind) {
  case SYNTAX_STATEMENT_BLOCK: {
    statement->kind = CHECKED_STATEMENT_BLOCK;
    scope_enter();
    CheckedStatement head = {}, *tail = &head;
    for (SyntaxStatement* s = syntax->statements; s != nullptr; s = s->next) {
      tail = tail->next = check_statement(s);
    }
    statement->statements = head.next;
    scope_leave();
    return statement;
  }
  case SYNTAX_STATEMENT_VARIABLE: {
    statement->kind = CHECKED_STATEMENT_VARIABLE;
    CheckedVariable* variable = calloc(1, sizeof(CheckedVariable));
    variable->syntax = syntax->variable;
    variable->type = check_type(syntax->variable->type);
    statement->variable = variable;
    statement->expression = check_expression(syntax->expression);
    if (!coerce(&statement->expression, variable->type)) {
      error("variable '%s' is %s, but its initializer is %s",
        syntax->variable->name, type_name(variable->type), type_name(statement->expression->type)
      );
    }
    symbol_declare(SYMBOL_VARIABLE, syntax->variable->name)->variable = variable;
    variable->next = function_current->locals;
    function_current->locals = variable;
    return statement;
  }
  case SYNTAX_STATEMENT_ASSIGNMENT:
    statement->kind = CHECKED_STATEMENT_ASSIGNMENT;
    statement->target = check_expression(syntax->target);
    if (!addressable(statement->target)) {
      error("can't assign to this expression");
    }
    statement->expression = check_expression(syntax->expression);
    if (!coerce(&statement->expression, statement->target->type)) {
      error("can't assign %s to %s",
        type_name(statement->expression->type), type_name(statement->target->type)
      );
    }
    return statement;
  case SYNTAX_STATEMENT_RETURN: {
    statement->kind = CHECKED_STATEMENT_RETURN;
    char* name = function_current->syntax->name;
    if (syntax->expression == nullptr) {
      if (function_current->type->kind != CHECKED_TYPE_VOID) {
        error("function '%s' returns %s, but this returns void", name, type_name(function_current->type));
      }
    } else {
      statement->expression = check_expression(syntax->expression);
      if (!coerce(&statement->expression, function_current->type)) {
        error("function '%s' returns %s, but this returns %s",
          name, type_name(function_current->type), type_name(statement->expression->type)
        );
      }
    }
    return statement;
  }
  case SYNTAX_STATEMENT_EXPRESSION:
    statement->kind = CHECKED_STATEMENT_EXPRESSION;
    statement->expression = check_expression(syntax->expression);
    return statement;
  }
  unreachable();
}

static CheckedFunction* check_function(SyntaxFunction* syntax, SyntaxType* type_arguments) {
  // Resolve type arguments
  size_t count = count_types(type_arguments);
  CheckedType** arguments = calloc(count, sizeof(CheckedType*));
  CheckedType** argument = arguments;
  for (SyntaxType* t = type_arguments; t != nullptr; t = t->next) {
    *argument++ = check_type(t);
  }

  // See if there's already an instance for this specification
  for (Instance* i = instances; i != nullptr; i = i->next) {
    if (i->syntax != syntax) {
      continue;
    }
    bool equal = true;
    for (size_t j = 0; j < count; j++) {
      if (!type_equals(i->type_arguments[j], arguments[j])) {
        equal = false;
        break;
      }
    }
    if (equal) {
      return i->function;
    }
  }

  CheckedFunction* function = calloc(1, sizeof(CheckedFunction));
  function->syntax = syntax;
  if (count == 0) {
    function->name = syntax->name;
  } else {
    function->name = calloc(strlen(syntax->name) + 22, sizeof(char));
    sprintf(function->name, "%s.%zu", syntax->name, ++instance_count);
  }

  // Create the new instance under the global scope, not the caller's
  Scope* caller_scope = scope_current;
  CheckedFunction* caller_function = function_current;
  scope_current = scope_global;
  scope_enter();

  argument = arguments;
  for (SyntaxTypeParameter* p = syntax->type_parameters; p != nullptr; p = p->next) {
    symbol_declare(SYMBOL_TYPE, p->name)->type = *argument++;
  }

  if (syntax->type == nullptr) {
    function->type = type_new(CHECKED_TYPE_VOID, 0, nullptr);
  } else {
    function->type = check_type(syntax->type);
  }
  CheckedVariable head = {}, *tail = &head;
  for (SyntaxVariable* p = syntax->parameters; p != nullptr; p = p->next) {
    tail = tail->next = calloc(1, sizeof(CheckedVariable));
    tail->syntax = p;
    tail->type = check_type(p->type);
    symbol_declare(SYMBOL_VARIABLE, p->name)->variable = tail;
  }
  function->parameters = head.next;

  // Add it to the cache before checking the body, so recursive calls find it.
  Instance* instance = calloc(1, sizeof(Instance));
  instance->syntax = syntax;
  instance->type_arguments = arguments;
  instance->function = function;
  instance->next = instances;
  instances = instance;

  function_current = function;
  function->body = check_statement(syntax->body);
  if (function->type->kind != CHECKED_TYPE_VOID && !terminates(function->body)) {
    error("function '%s' doesn't return a value on every path", syntax->name);
  }

  // Restore previous scope
  scope_current = caller_scope;
  function_current = caller_function;
  return function;
}

CheckedProgram* check(SyntaxProgram* syntax) {
  scope_enter();
  scope_global = scope_current;

  // Declare built-in integer types.
  static const struct {
    char* name;
    size_t size;
    bool is_signed;
  } integer_types[] = {
    { "i8", 1, true }, { "i16", 2, true }, { "i32", 4, true }, { "i64", 8, true },
    { "u8", 1, false }, { "u16", 2, false }, { "u32", 4, false }, { "u64", 8, false },
  };
  for (size_t i = 0; i < countof(integer_types); i++) {
    CheckedType* type = type_new(CHECKED_TYPE_INTEGER, integer_types[i].size, nullptr);
    type->is_signed = integer_types[i].is_signed;
    symbol_declare(SYMBOL_TYPE, integer_types[i].name)->type = type;
  }

  // Declare all functions.
  for (SyntaxFunction* f = syntax->functions; f != nullptr; f = f->next) {
    Symbol* symbol = symbol_declare(SYMBOL_FUNCTION, f->name);
    symbol->function = f;
  }

  // Check every function without type parameters.
  // Generic functions are only checked when they're instantiated by a call.
  for (SyntaxFunction* f = syntax->functions; f != nullptr; f = f->next) {
    if (f->type_parameters == nullptr) {
      check_function(f, nullptr);
    }
  }

  CheckedProgram* program = calloc(1, sizeof(CheckedProgram));
  for (Instance* i = instances; i != nullptr; i = i->next) {
    i->function->next = program->functions;
    program->functions = i->function;
  }

  scope_leave();
  return program;
}
