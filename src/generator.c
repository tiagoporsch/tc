#include "generator.h"

#include <assert.h>
#include <inttypes.h>
#include <stdarg.h>

static FILE* assembly_output;
static Function* current_function;
static size_t string_count;

__attribute__((format(printf, 1, 2)))
static void emit(char* format, ...) {
  va_list arguments;
  va_start(arguments, format);
  vfprintf(assembly_output, format, arguments);
  va_end(arguments);
  fprintf(assembly_output, "\n");
}

// Values live in %rax.
// Values whose size is less than 8 get zero or sign extended.
// Values whose size is 16 use %rax for the first 8 bytes and %rdx for the last 8.

// Pushes %rax into the stack.
static void push() {
  emit("  push %%rax");
}

// Pushes a value of the given type into the stack, keeping its memory layout.
static void push_value(Type* type) {
  if (type->size == 16) {
    emit("  push %%rdx");
  }
  push();
}

// Pops from the stack into `reg`.
static void pop(const char* reg) {
  emit("  pop %s", reg);
}

// Loads the value of the given type at the address in %rax into %rax.
static void load(Type* type) {
  switch (type->size) {
  case 1:
    emit(type->is_signed ? "  movsbq (%%rax), %%rax" : "  movzbl (%%rax), %%eax");
    return;
  case 2:
    emit(type->is_signed ? "  movswq (%%rax), %%rax" : "  movzwl (%%rax), %%eax");
    return;
  case 4:
    emit(type->is_signed ? "  movslq (%%rax), %%rax" : "  mov (%%rax), %%eax");
    return;
  case 8:
    emit("  mov (%%rax), %%rax");
    return;
  case 16:
    emit("  mov 8(%%rax), %%rdx");
    emit("  mov (%%rax), %%rax");
    return;
  }
  unreachable();
}

// Stores the value of the given type in %rax at the address in %rdi.
static void store(Type* type) {
  switch (type->size) {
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
  case 16:
    emit("  mov %%rax, (%%rdi)");
    emit("  mov %%rdx, 8(%%rdi)");
    return;
  }
  unreachable();
}

// Wraps the integer in %rax to the given type.
static void truncate(Type* type) {
  switch (type->size) {
  case 1:
    emit(type->is_signed ? "  movsbq %%al, %%rax" : "  movzbl %%al, %%eax");
    return;
  case 2:
    emit(type->is_signed ? "  movswq %%ax, %%rax" : "  movzwl %%ax, %%eax");
    return;
  case 4:
    emit(type->is_signed ? "  movslq %%eax, %%rax" : "  mov %%eax, %%eax");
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
  case EXPRESSION_INDEX:
    generate_expression(expression->operand);
    push();
    generate_expression(expression->index);
    emit("  imul $%zu, %%rax", expression->type->size);
    pop("%rdi");
    emit("  add %%rdi, %%rax");
    return;
  case EXPRESSION_INTEGER:
  case EXPRESSION_STRING:
  case EXPRESSION_CAST:
  case EXPRESSION_LENGTH:
  case EXPRESSION_SYSCALL:
  case EXPRESSION_CALL:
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
  case EXPRESSION_INTEGER:
    emit("  movabsq $%" PRIu64 ", %%rax", expression->integer);
    return;
  case EXPRESSION_STRING: {
    size_t id = string_count++;
    emit("  .pushsection .rodata");
    emit(".L.string.%zu:", id);
    for (size_t i = 0; i < expression->length; i++) {
      emit("  .byte %u", (unsigned char) expression->string[i]);
    }
    emit("  .popsection");
    emit("  lea .L.string.%zu(%%rip), %%rax", id);
    emit("  mov $%zu, %%rdx", expression->length);
    return;
  }
  case EXPRESSION_IDENTIFIER:
    generate_address(expression);
    load(expression->type);
    return;

  case EXPRESSION_CAST:
    generate_expression(expression->operand);
    truncate(expression->type);
    return;
  case EXPRESSION_LENGTH:
    generate_expression(expression->operand);
    emit("  mov %%rdx, %%rax");
    return;
  case EXPRESSION_SYSCALL: {
    static const char* registers[] = { "%rax", "%rdi", "%rsi", "%rdx", "%r10", "%r8", "%r9" };
    size_t count = 0;
    for (Expression* a = expression->arguments; a != nullptr; a = a->next) {
      generate_expression(a);
      push();
      count++;
    }
    while (count > 0) {
      pop(registers[--count]);
    }
    emit("  syscall");
    return;
  }

  case EXPRESSION_CALL: {
    size_t arguments_size = 0;
    for (Expression* a = expression->arguments; a != nullptr; a = a->next) {
      generate_expression(a);
      push_value(a->type);
      arguments_size += a->type->size == 16 ? 16 : 8;
    }
    emit("  call %s", expression->function->name);
    if (arguments_size > 0) {
      emit("  add $%zu, %%rsp", arguments_size);
    }
    return;
  }
  case EXPRESSION_DEREFERENCE:
    generate_expression(expression->operand);
    load(expression->type);
    return;
  case EXPRESSION_INDEX:
    generate_address(expression);
    load(expression->type);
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
    if (!expression->type->is_signed) {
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
