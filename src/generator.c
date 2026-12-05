#include "generator.h"

#include <assert.h>
#include <inttypes.h>
#include <stdarg.h>

static FILE* assembly_output;
static Function* current_function;

__attribute__((format(printf, 1, 2)))
static void emit(char* format, ...) {
  va_list arguments;
  va_start(arguments, format);
  vfprintf(assembly_output, format, arguments);
  va_end(arguments);
  fprintf(assembly_output, "\n");
}

static size_t type_size(Type* type) {
  switch (type->kind) {
  case TYPE_U8:
    return 1;
  case TYPE_I64:
  case TYPE_POINTER:
    return 8;
  }
  unreachable();
}

static bool type_is_signed(Type* type) {
  switch (type->kind) {
  case TYPE_I64:
    return true;
  case TYPE_U8:
  case TYPE_POINTER:
    return false;
  }
  unreachable();
}

// Pushes %rax into the stack.
static void push() {
  emit("  push %%rax");
}

// Pops from the stack into `reg`.
static void pop(const char* reg) {
  emit("  pop %s", reg);
}

// Loads the value of the given type at the address in %rax into %rax.
static void load(Type* type) {
  bool is_signed = type_is_signed(type);
  switch (type_size(type)) {
  case 1:
    emit(is_signed ? "  movsbq (%%rax), %%rax" : "  movzbl (%%rax), %%eax");
    return;
  case 2:
    emit(is_signed ? "  movswq (%%rax), %%rax" : "  movzwl (%%rax), %%eax");
    return;
  case 4:
    emit(is_signed ? "  movslq (%%rax), %%rax" : "  mov (%%rax), %%eax");
    return;
  case 8:
    emit("  mov (%%rax), %%rax");
    return;
  }
  unreachable();
}

// Stores the value of the given type in %rax at the address in %rdi.
static void store(Type* type) {
  switch (type_size(type)) {
  case 1:
    emit("  mov %%al, (%%rdi)");
    return;
  case 2:
    emit("  mov %%ax, (%%rdi)");
    return;
  case 4:
    emit("  mov %%eax, (%%rdi)");
    return;
  case 8:
    emit("  mov %%rax, (%%rdi)");
    return;
  }
  unreachable();
}

// Wraps the integer in %rax to the given type.
static void truncate(Type* type) {
  bool is_signed = type_is_signed(type);
  switch (type_size(type)) {
  case 1:
    emit(is_signed ? "  movsbq %%al, %%rax" : "  movzbl %%al, %%eax");
    return;
  case 2:
    emit(is_signed ? "  movswq %%ax, %%rax" : "  movzwl %%ax, %%eax");
    return;
  case 4:
    emit(is_signed ? "  movslq %%eax, %%rax" : "  mov %%eax, %%eax");
    return;
  case 8:
    return;
  }
  unreachable();
}

static void generate_expression(Expression* expression);

static void generate_address(Expression* expression) {
  switch (expression->kind) {
  case EXPRESSION_IDENTIFIER:
    emit("  lea %" PRId64 "(%%rbp), %%rax", expression->variable->offset);
    return;
  case EXPRESSION_DEREFERENCE:
    generate_expression(expression->operand);
    return;
  case EXPRESSION_LITERAL:
  case EXPRESSION_CALL:
  case EXPRESSION_CAST:
  case EXPRESSION_NEGATE:
  case EXPRESSION_ADDRESS:
  case EXPRESSION_ADD:
  case EXPRESSION_SUBTRACT:
  case EXPRESSION_MULTIPLY:
  case EXPRESSION_DIVIDE:
    break;
  }
  unreachable();
}

static void generate_expression(Expression* expression) {
  switch (expression->kind) {
  case EXPRESSION_LITERAL:
    switch (expression->literal->kind) {
    case LITERAL_INTEGER:
      emit("  movabsq $%" PRIu64 ", %%rax", expression->literal->integer);
      return;
    }
    return;
  case EXPRESSION_IDENTIFIER:
    generate_address(expression);
    load(expression->type);
    return;

  case EXPRESSION_CALL: {
    size_t count = 0;
    for (Expression* a = expression->arguments; a != nullptr; a = a->next) {
      generate_expression(a);
      push();
      count++;
    }
    emit("  call %s", expression->function->name);
    if (count > 0) {
      emit("  add $%zu, %%rsp", 8 * count);
    }
    return;
  }
  case EXPRESSION_DEREFERENCE:
    generate_expression(expression->operand);
    load(expression->type);
    return;
  case EXPRESSION_CAST:
    generate_expression(expression->operand);
    truncate(expression->type);
    return;

  case EXPRESSION_NEGATE:
    generate_expression(expression->operand);
    emit("  neg %%rax");
    truncate(expression->type);
    return;
  case EXPRESSION_ADDRESS:
    generate_address(expression->operand);
    return;

  case EXPRESSION_ADD:
    generate_expression(expression->left);
    push();
    generate_expression(expression->right);
    pop("%rdi");
    emit("  add %%rdi, %%rax");
    truncate(expression->type);
    return;
  case EXPRESSION_SUBTRACT:
    generate_expression(expression->left);
    push();
    generate_expression(expression->right);
    pop("%rdi");
    emit("  xchgq %%rax, %%rdi");
    emit("  sub %%rdi, %%rax");
    truncate(expression->type);
    return;
  case EXPRESSION_MULTIPLY:
    generate_expression(expression->left);
    push();
    generate_expression(expression->right);
    pop("%rdi");
    emit("  imul %%rdi, %%rax");
    truncate(expression->type);
    return;
  case EXPRESSION_DIVIDE:
    generate_expression(expression->left);
    push();
    generate_expression(expression->right);
    pop("%rdi");
    emit("  xchgq %%rax, %%rdi");
    if (!type_is_signed(expression->type)) {
      emit("  xor %%edx, %%edx");
      emit("  div %%rdi");
    } else {
      emit("  cqo");
      emit("  idiv %%rdi");
    }
    return;
  }
}

static void generate_statement(Statement* statement) {
  switch (statement->kind) {
  case STATEMENT_BLOCK:
    for (Statement* s = statement->statements; s != nullptr; s = s->next) {
      generate_statement(s);
    }
    break;
  case STATEMENT_RETURN:
    if (statement->expression != nullptr) {
      generate_expression(statement->expression);
    }
    emit("  jmp .L.return.%s", current_function->name);
    break;
  case STATEMENT_VARIABLE:
    generate_expression(statement->expression);
    emit("  lea %" PRId64 "(%%rbp), %%rdi", statement->variable->offset);
    store(statement->variable->type);
    break;
  case STATEMENT_ASSIGNMENT:
    generate_address(statement->target);
    push();
    generate_expression(statement->expression);
    pop("%rdi");
    store(statement->target->type);
    break;
  case STATEMENT_EXPRESSION:
    generate_expression(statement->expression);
    break;
  }
}

static void generate_function(Function* function) {
  current_function = function;

  emit("  .text");
  emit("  .globl %s", function->name);
  emit("  .type %s, @function", function->name);
  emit("%s:", function->name);
  emit("  push %%rbp");
  emit("  mov %%rsp, %%rbp");
  if (function->stack_size > 0) {
    emit("  sub $%" PRId64 ", %%rsp", function->stack_size);
  }

  generate_statement(function->statement);

  emit(".L.return.%s:", function->name);
  emit("  mov %%rbp, %%rsp");
  emit("  pop %%rbp");
  emit("  ret");
}

void generate(Program* program, FILE* output) {
  assembly_output = output;
	for (Function* f = program->functions; f != nullptr; f = f->next) {
	  generate_function(f);
	}
}
