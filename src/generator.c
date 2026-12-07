#include "generator.h"
#include "util.h"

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

// Extends the integer in %rax so that it fills 8 bytes, wrapping it to the given type.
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

// Replaces the address on top of the stack with the value of the given type it points to.
static void load(Type* type) {
  emit("  pop %%rax");
  switch (type->size) {
  case 1:
    emit(type->is_signed ? "  movsbq (%%rax), %%rax" : "  movzbl (%%rax), %%eax");
    emit("  push %%rax");
    return;
  case 2:
    emit(type->is_signed ? "  movswq (%%rax), %%rax" : "  movzwl (%%rax), %%eax");
    emit("  push %%rax");
    return;
  case 4:
    emit(type->is_signed ? "  movslq (%%rax), %%rax" : "  mov (%%rax), %%eax");
    emit("  push %%rax");
    return;
  }
  for (int64_t offset = align(type->size, 8) - 8; offset >= 0; offset -= 8) {
    emit("  pushq %" PRId64 "(%%rax)", offset);
  }
}

// Pops a value of the given type, then the address beneath it, and stores the value there.
static void store(Type* type) {
  emit("  mov %" PRId64 "(%%rsp), %%rdi", align(type->size, 8));
  switch (type->size) {
  case 1:
    emit("  pop %%rax");
    emit("  mov %%al, (%%rdi)");
    break;
  case 2:
    emit("  pop %%rax");
    emit("  mov %%ax, (%%rdi)");
    break;
  case 4:
    emit("  pop %%rax");
    emit("  mov %%eax, (%%rdi)");
    break;
  default:
    for (int64_t offset = 0; offset < align(type->size, 8); offset += 8) {
      emit("  pop %%rax");
      emit("  mov %%rax, %" PRId64 "(%%rdi)", offset);
    }
    break;
  }
  emit("  add $8, %%rsp");
}

static void generate_expression(Expression* expression);

// Pushes the address of an addressable expression.
static void generate_address(Expression* expression) {
  switch (expression->kind) {
  case EXPRESSION_IDENTIFIER:
    emit("  lea %" PRId64 "(%%rbp), %%rax", expression->variable->offset);
    emit("  push %%rax");
    return;
  case EXPRESSION_DEREFERENCE:
    generate_expression(expression->operand);
    return;
  case EXPRESSION_INDEX:
    // The slice's data pointer is on top of its length, which is not checked.
    generate_expression(expression->operand);
    generate_expression(expression->index);
    emit("  pop %%rax");
    emit("  imul $%zu, %%rax", expression->type->size);
    emit("  pop %%rdi");
    emit("  add $8, %%rsp");
    emit("  add %%rdi, %%rax");
    emit("  push %%rax");
    return;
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
    break;
  }
  unreachable();
}

static void generate_expression(Expression* expression) {
  switch (expression->kind) {
  case EXPRESSION_NULL:
    for (int64_t offset = 0; offset < align(expression->type->size, 8); offset += 8) {
      emit("  push $0");
    }
    return;
  case EXPRESSION_INTEGER:
    emit("  movabsq $%" PRIu64 ", %%rax", expression->integer);
    emit("  push %%rax");
    return;
  case EXPRESSION_STRING: {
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
  case EXPRESSION_IDENTIFIER:
    generate_address(expression);
    load(expression->type);
    return;

  case EXPRESSION_CAST:
    generate_expression(expression->operand);
    if (expression->type->kind == TYPE_OPTIONAL) {
      emit("  push $1");
    } else {
      emit("  pop %%rax");
      truncate(expression->type);
      emit("  push %%rax");
    }
    return;
  case EXPRESSION_LENGTH:
    // Drop the slice's pointer, leaving just its length.
    generate_expression(expression->operand);
    emit("  add $8, %%rsp");
    return;
  case EXPRESSION_SYSCALL: {
    static const char* registers[] = { "%rax", "%rdi", "%rsi", "%rdx", "%r10", "%r8", "%r9" };
    size_t argument_count = 0;
    for (Expression* a = expression->arguments; a != nullptr; a = a->next) {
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

  case EXPRESSION_UNWRAP:
    // Pop the tag, leaving the value. Unwrapping null crashes.
    generate_expression(expression->operand);
    emit("  pop %%rax");
    emit("  test %%rax, %%rax");
    emit("  jnz 1f");
    emit("  ud2");
    emit("1:");
    return;
  case EXPRESSION_DEREFERENCE:
    generate_expression(expression->operand);
    load(expression->type);
    return;
  case EXPRESSION_INDEX:
    generate_address(expression);
    load(expression->type);
    return;
  case EXPRESSION_CALL: {
    // Reserve the return value's slot.
    if (expression->type->size > 0) {
      emit("  sub $%" PRId64 ", %%rsp", align(expression->type->size, 8));
    }
    int64_t arguments_size = 0;
    for (Expression* a = expression->arguments; a != nullptr; a = a->next) {
      generate_expression(a);
      arguments_size += align(a->type->size, 8);
    }
    emit("  call %s", expression->function->name);
    if (arguments_size > 0) {
      emit("  add $%" PRId64 ", %%rsp", arguments_size);
    }
    return;
  }

  case EXPRESSION_NEGATE:
    generate_expression(expression->operand);
    emit("  pop %%rax");
    emit("  neg %%rax");
    truncate(expression->type);
    emit("  push %%rax");
    return;
  case EXPRESSION_ADDRESS:
    generate_address(expression->operand);
    return;

  case EXPRESSION_ADD:
    generate_expression(expression->left);
    generate_expression(expression->right);
    emit("  pop %%rdi");
    emit("  pop %%rax");
    emit("  add %%rdi, %%rax");
    truncate(expression->type);
    emit("  push %%rax");
    return;
  case EXPRESSION_SUBTRACT:
    generate_expression(expression->left);
    generate_expression(expression->right);
    emit("  pop %%rdi");
    emit("  pop %%rax");
    emit("  sub %%rdi, %%rax");
    truncate(expression->type);
    emit("  push %%rax");
    return;
  case EXPRESSION_MULTIPLY:
    generate_expression(expression->left);
    generate_expression(expression->right);
    emit("  pop %%rdi");
    emit("  pop %%rax");
    emit("  imul %%rdi, %%rax");
    truncate(expression->type);
    emit("  push %%rax");
    return;
  case EXPRESSION_DIVIDE:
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

static void generate_statement(Statement* statement) {
  switch (statement->kind) {
  case STATEMENT_BLOCK:
    for (Statement* s = statement->statements; s != nullptr; s = s->next) {
      generate_statement(s);
    }
    return;
  case STATEMENT_RETURN:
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
  case STATEMENT_VARIABLE:
    emit("  lea %" PRId64 "(%%rbp), %%rax", statement->variable->offset);
    emit("  push %%rax");
    generate_expression(statement->expression);
    store(statement->variable->type);
    return;
  case STATEMENT_ASSIGNMENT:
    generate_address(statement->target);
    generate_expression(statement->expression);
    store(statement->target->type);
    return;
  case STATEMENT_EXPRESSION:
    generate_expression(statement->expression);
    // Drop ignored expression values from the top of the stack.
    if (statement->expression->type->size > 0) {
      emit("  add $%" PRId64 ", %%rsp", align(statement->expression->type->size, 8));
    }
    return;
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

  emit("  .text");
  emit("  .globl _start");
  emit("_start:");
  emit("  sub $8, %%rsp");
  emit("  call main");
  emit("  pop %%rdi");
  emit("  mov $60, %%eax");
  emit("  syscall");

  for (Function* f = program->functions; f != nullptr; f = f->next) {
    generate_function(f);
  }
}
