#include "generator.h"
#include "checker.h"
#include "util.h"

#include <assert.h>
#include <inttypes.h>
#include <stdarg.h>

static FILE* assembly_output;
static CheckedFunction* current_function;
static size_t string_count;

__attribute__((format(printf, 1, 2)))
static void emit(char* format, ...) {
  va_list arguments;
  va_start(arguments, format);
  vfprintf(assembly_output, format, arguments);
  va_end(arguments);
  fprintf(assembly_output, "\n");
}

// Extends the integer in %rax so that it fills 8 bytes, wrapping it to the given type.
static void truncate(CheckedType* type) {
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

// Replaces the address on top of the stack with the value of the given type it points to.
static void load(CheckedType* type) {
  emit("  pop %%rax");
  size_t words = type->size / 8;
  size_t tail = type->size % 8;
  if (tail > 0) {
    int64_t offset = words * 8;
    CheckedType* tail_type = type;
    while (tail_type->kind == CHECKED_TYPE_OPTIONAL) {
      tail_type = tail_type->base;
    }
    bool is_signed = tail_type->is_signed;
    switch (tail) {
    case 1:
      emit(is_signed ? "  movsbq %" PRId64 "(%%rax), %%rdi" : "  movzbl %" PRId64 "(%%rax), %%edi", offset);
      break;
    case 2:
      emit(is_signed ? "  movswq %" PRId64 "(%%rax), %%rdi" : "  movzwl %" PRId64 "(%%rax), %%edi", offset);
      break;
    case 4:
      emit(is_signed ? "  movslq %" PRId64 "(%%rax), %%rdi" : "  mov %" PRId64 "(%%rax), %%edi", offset);
      break;
    default:
      unreachable();
    }
    emit("  push %%rdi");
  }
  for (int64_t offset = words * 8 - 8; offset >= 0; offset -= 8) {
    emit("  pushq %" PRId64 "(%%rax)", offset);
  }
}

// Pops a value of the given type, then the address beneath it, and stores the value there.
static void store(CheckedType* type) {
  emit("  mov %" PRId64 "(%%rsp), %%rdi", align(type->size, 8));
  size_t words = type->size / 8;
  size_t tail = type->size % 8;
  for (size_t offset = 0; offset < words * 8; offset += 8) {
    emit("  pop %%rax");
    emit("  mov %%rax, %zu(%%rdi)", offset);
  }
  if (tail > 0) {
    // Only the tail's own bytes are written, so whatever follows in memory is kept.
    emit("  pop %%rax");
    switch (tail) {
    case 1:
      emit("  mov %%al, %zu(%%rdi)", words * 8);
      break;
    case 2:
      emit("  mov %%ax, %zu(%%rdi)", words * 8);
      break;
    case 4:
      emit("  mov %%eax, %zu(%%rdi)", words * 8);
      break;
    default:
      unreachable();
    }
  }
  emit("  add $8, %%rsp");
}

static void generate_expression(CheckedExpression* expression);

static void generate_address(CheckedExpression* expression) {
  switch (expression->kind) {
  case CHECKED_EXPRESSION_VARIABLE:
    emit("  lea %" PRId64 "(%%rbp), %%rax", expression->variable->offset);
    emit("  push %%rax");
    return;
  case CHECKED_EXPRESSION_DEREFERENCE:
    generate_expression(expression->operand);
    return;
  case CHECKED_EXPRESSION_INDEX:
    generate_expression(expression->operand);
    generate_expression(expression->index);
    emit("  pop %%rax");
    emit("  imul $%zu, %%rax", expression->type->size);
    emit("  pop %%rdi");
    emit("  add $8, %%rsp");
    emit("  add %%rdi, %%rax");
    emit("  push %%rax");
    return;
  case CHECKED_EXPRESSION_NULL:
  case CHECKED_EXPRESSION_INTEGER:
  case CHECKED_EXPRESSION_STRING:
  case CHECKED_EXPRESSION_CONVERT:
  case CHECKED_EXPRESSION_WRAP:
  case CHECKED_EXPRESSION_LENGTH:
  case CHECKED_EXPRESSION_SYSCALL:
  case CHECKED_EXPRESSION_SLICE:
  case CHECKED_EXPRESSION_UNWRAP:
  case CHECKED_EXPRESSION_CALL:
  case CHECKED_EXPRESSION_NEGATE:
  case CHECKED_EXPRESSION_ADDRESS:
  case CHECKED_EXPRESSION_ADD:
  case CHECKED_EXPRESSION_SUBTRACT:
  case CHECKED_EXPRESSION_MULTIPLY:
  case CHECKED_EXPRESSION_DIVIDE:
    break;
  }
  unreachable();
}

static void generate_expression(CheckedExpression* expression) {
  switch (expression->kind) {
  case CHECKED_EXPRESSION_NULL:
    for (int64_t offset = 0; offset < align(expression->type->size, 8); offset += 8) {
      emit("  push $0");
    }
    return;
  case CHECKED_EXPRESSION_INTEGER:
    emit("  movabsq $%" PRIu64 ", %%rax", expression->integer);
    emit("  push %%rax");
    return;
  case CHECKED_EXPRESSION_STRING: {
    size_t id = string_count++;
    emit("  .pushsection .rodata");
    emit(".L.string.%zu:", id);
    for (size_t i = 0; i < expression->length; i++) {
      emit("  .byte %u", (unsigned char) expression->string[i]);
    }
    emit("  .popsection");
    emit("  mov $%zu, %%rax", expression->length);
    emit("  push %%rax");
    emit("  lea .L.string.%zu(%%rip), %%rax", id);
    emit("  push %%rax");
    return;
  }
  case CHECKED_EXPRESSION_VARIABLE:
    generate_address(expression);
    load(expression->type);
    return;

  case CHECKED_EXPRESSION_CONVERT:
    generate_expression(expression->operand);
    emit("  pop %%rax");
    truncate(expression->type);
    emit("  push %%rax");
    return;
  case CHECKED_EXPRESSION_WRAP:
    // Push the tag on top of the value.
    generate_expression(expression->operand);
    emit("  push $1");
    return;
  case CHECKED_EXPRESSION_LENGTH:
    // Drop the slice's pointer, leaving just its length.
    generate_expression(expression->operand);
    emit("  add $8, %%rsp");
    return;
  case CHECKED_EXPRESSION_SYSCALL: {
    static const char* registers[] = { "%rax", "%rdi", "%rsi", "%rdx", "%r10", "%r8", "%r9" };
    size_t argument_count = 0;
    for (CheckedExpression* a = expression->arguments; a != nullptr; a = a->next) {
      generate_expression(a);
      argument_count++;
    }
    while (argument_count > 0) {
      emit("  pop %s", registers[--argument_count]);
    }
    emit("  syscall");
    emit("  push %%rax");
    return;
  }
  case CHECKED_EXPRESSION_SLICE:
    // Same layout as a string literal: the length, with the address on top.
    generate_expression(expression->arguments->next);
    generate_expression(expression->arguments);
    return;

  case CHECKED_EXPRESSION_UNWRAP:
    // Pop the tag, leaving the value. Unwrapping null crashes.
    generate_expression(expression->operand);
    emit("  pop %%rax");
    emit("  test %%rax, %%rax");
    emit("  jnz 1f");
    emit("  ud2");
    emit("1:");
    return;
  case CHECKED_EXPRESSION_DEREFERENCE:
    generate_expression(expression->operand);
    load(expression->type);
    return;
  case CHECKED_EXPRESSION_INDEX:
    generate_address(expression);
    load(expression->type);
    return;
  case CHECKED_EXPRESSION_CALL: {
    // Reserve the return value's slot.
    if (expression->type->size > 0) {
      emit("  sub $%" PRId64 ", %%rsp", align(expression->type->size, 8));
    }
    int64_t arguments_size = 0;
    for (CheckedExpression* a = expression->arguments; a != nullptr; a = a->next) {
      generate_expression(a);
      arguments_size += align(a->type->size, 8);
    }
    emit("  call %s", expression->function->name);
    if (arguments_size > 0) {
      emit("  add $%" PRId64 ", %%rsp", arguments_size);
    }
    return;
  }

  case CHECKED_EXPRESSION_NEGATE:
    generate_expression(expression->operand);
    emit("  pop %%rax");
    emit("  neg %%rax");
    truncate(expression->type);
    emit("  push %%rax");
    return;
  case CHECKED_EXPRESSION_ADDRESS:
    generate_address(expression->operand);
    return;

  case CHECKED_EXPRESSION_ADD:
    generate_expression(expression->left);
    generate_expression(expression->right);
    emit("  pop %%rdi");
    emit("  pop %%rax");
    emit("  add %%rdi, %%rax");
    truncate(expression->type);
    emit("  push %%rax");
    return;
  case CHECKED_EXPRESSION_SUBTRACT:
    generate_expression(expression->left);
    generate_expression(expression->right);
    emit("  pop %%rdi");
    emit("  pop %%rax");
    emit("  sub %%rdi, %%rax");
    truncate(expression->type);
    emit("  push %%rax");
    return;
  case CHECKED_EXPRESSION_MULTIPLY:
    generate_expression(expression->left);
    generate_expression(expression->right);
    emit("  pop %%rdi");
    emit("  pop %%rax");
    emit("  imul %%rdi, %%rax");
    truncate(expression->type);
    emit("  push %%rax");
    return;
  case CHECKED_EXPRESSION_DIVIDE:
    generate_expression(expression->left);
    generate_expression(expression->right);
    emit("  pop %%rdi");
    emit("  pop %%rax");
    if (expression->type->is_signed) {
      emit("  cqo");
      emit("  idiv %%rdi");
    } else {
      emit("  xor %%edx, %%edx");
      emit("  div %%rdi");
    }
    emit("  push %%rax");
    return;
  }
}

static void generate_statement(CheckedStatement* statement) {
  switch (statement->kind) {
  case CHECKED_STATEMENT_BLOCK:
    for (CheckedStatement* s = statement->statements; s != nullptr; s = s->next) {
      generate_statement(s);
    }
    return;
  case CHECKED_STATEMENT_RETURN:
    if (statement->expression != nullptr) {
      // Copy the whole slot, so the caller gets a properly extended stack value.
      generate_expression(statement->expression);
      for (int64_t offset = 0; offset < align(statement->expression->type->size, 8); offset += 8) {
        emit("  pop %%rax");
        emit("  mov %%rax, %" PRId64 "(%%rbp)", current_function->return_offset + offset);
      }
    }
    emit("  jmp .L.return.%s", current_function->name);
    return;
  case CHECKED_STATEMENT_VARIABLE:
    emit("  lea %" PRId64 "(%%rbp), %%rax", statement->variable->offset);
    emit("  push %%rax");
    generate_expression(statement->expression);
    store(statement->variable->type);
    return;
  case CHECKED_STATEMENT_ASSIGNMENT:
    generate_address(statement->target);
    generate_expression(statement->expression);
    store(statement->target->type);
    return;
  case CHECKED_STATEMENT_EXPRESSION:
    generate_expression(statement->expression);
    // Drop ignored expression values from the top of the stack.
    if (statement->expression->type->size > 0) {
      emit("  add $%" PRId64 ", %%rsp", align(statement->expression->type->size, 8));
    }
    return;
  }
}

static void generate_function(CheckedFunction* function) {
  current_function = function;

  emit("  .text");
  emit("  .globl %s", function->name);
  emit("  .type %s, @function", function->name);
  emit("%s:", function->name);
  emit("  push %%rbp");
  emit("  mov %%rsp, %%rbp");

  int64_t arguments_size = 0;
  for (CheckedVariable* p = function->parameters; p != nullptr; p = p->next) {
    arguments_size += align(p->type->size, 8);
  }
  function->return_offset = 16 + arguments_size;
  for (CheckedVariable* p = function->parameters; p != nullptr; p = p->next) {
    arguments_size -= align(p->type->size, 8);
    p->offset = 16 + arguments_size;
  }
  int64_t stack_size = 0;
  for (CheckedVariable* v = function->locals; v != nullptr; v = v->next) {
    stack_size += align(v->type->size, 8);
    v->offset = -stack_size;
  }
  if (stack_size > 0) {
    emit("  sub $%" PRId64 ", %%rsp", stack_size);
  }

  generate_statement(function->body);

  emit(".L.return.%s:", function->name);
  emit("  mov %%rbp, %%rsp");
  emit("  pop %%rbp");
  emit("  ret");
}

void generate(CheckedProgram* program, FILE* output) {
  assembly_output = output;

  emit("  .text");
  emit("  .globl _start");
  emit("_start:");
  emit("  sub $8, %%rsp");
  emit("  call main");
  emit("  pop %%rdi");
  emit("  mov $60, %%eax");
  emit("  syscall");

  for (CheckedFunction* f = program->functions; f != nullptr; f = f->next) {
    generate_function(f);
  }
}
