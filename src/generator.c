#include "generator.h"
#include "checker.h"
#include "util.h"

#include <assert.h>
#include <inttypes.h>
#include <stdarg.h>

static FILE* assembly_output;
static size_t label_count;
static size_t current_loop_id;

__attribute__((format(printf, 1, 2)))
static void emit(char* format, ...) {
  va_list arguments;
  va_start(arguments, format);
  vfprintf(assembly_output, format, arguments);
  va_end(arguments);
  fprintf(assembly_output, "\n");
}

// Extends the integer in %rax so that it fills 8 bytes, wrapping it to the given size.
static void truncate(size_t size, bool is_signed) {
  switch (size) {
  case 1: emit(is_signed ? "  movsbq %%al, %%rax" : "  movzbl %%al, %%eax"); return;
  case 2: emit(is_signed ? "  movswq %%ax, %%rax" : "  movzwl %%ax, %%eax"); return;
  case 4: emit(is_signed ? "  movslq %%eax, %%rax" : "  mov %%eax, %%eax"); return;
  case 8: return;
  }
  unreachable();
}

// Replaces the address on top of the stack with the value of the given type it points to.
static void load(Type* type) {
  static const char* rax[] = { [1] = "%al", [2] = "%ax", [4] = "%eax", [8] = "%rax" };

  // TODO: Need to think of something else when structs are added.

  Type* base = type;
  while (base->kind == TYPE_OPTIONAL)
    base = base->base;

  emit("  pop %%rdi");
  for (int64_t offset = align(type->size, 8) - 8; offset >= 0; offset -= 8) {
    size_t size = min(8, type->size - offset);
    emit("  mov %" PRId64 "(%%rdi), %s", offset, rax[size]);
    truncate(size, base->is_signed);
    emit("  push %%rax");
  }
}

// Pops a value of the given type, then the address beneath it, and stores the value there.
// Only the value's own bytes are written, so whatever follows in memory is kept.
static void store(Type* type) {
  static const char* rax[] = { [1] = "%al", [2] = "%ax", [4] = "%eax", [8] = "%rax" };

  emit("  mov %" PRId64 "(%%rsp), %%rdi", align(type->size, 8));
  for (size_t offset = 0; offset < type->size; offset += 8) {
    emit("  pop %%rax");
    emit("  mov %s, %zu(%%rdi)", rax[min(8, type->size - offset)], offset);
  }
  emit("  add $8, %%rsp");
}

static void generate_expression(Expression* expression);

static void generate_address(Expression* expression) {
  switch (expression->kind) {
  case EXPRESSION_VARIABLE:
    emit("  lea %" PRId64 "(%%rbp), %%rax", expression->variable->offset);
    emit("  push %%rax");
    return;
  case EXPRESSION_DEREFERENCE:
    generate_expression(expression->operand);
    return;
  case EXPRESSION_INDEX:
    generate_expression(expression->operand);
    generate_expression(expression->index);
    emit("  pop %%rax");
    emit("  imul $%zu, %%rax", expression->type->size);
    emit("  pop %%rdi");
    emit("  add $8, %%rsp");
    emit("  add %%rdi, %%rax");
    emit("  push %%rax");
    return;
  default:
    unreachable();
  }
}

static void generate_expression(Expression* expression) {
  switch (expression->kind) {
  case EXPRESSION_NULL:
    for (int64_t offset = 0; offset < align(expression->type->size, 8); offset += 8) {
      emit("  push $0");
    }
    return;
  case EXPRESSION_INTEGER:
    emit("  movabsq $%" PRId64 ", %%rax", expression->integer);
    emit("  push %%rax");
    return;
  case EXPRESSION_STRING: {
    size_t id = label_count++;
    emit("  .pushsection .rodata");
    emit(".L.string.%zu:", id);
    for (size_t i = 0; i < expression->length; i++)
      emit("  .byte %u", (unsigned char) expression->string[i]);
    emit("  .popsection");
    emit("  push $%zu", expression->length);
    emit("  lea .L.string.%zu(%%rip), %%rax", id);
    emit("  push %%rax");
    return;
  }

  case EXPRESSION_VARIABLE:
  case EXPRESSION_DEREFERENCE:
  case EXPRESSION_INDEX:
    generate_address(expression);
    load(expression->type);
    return;

  case EXPRESSION_CONVERT:
    generate_expression(expression->operand);
    emit("  pop %%rax");
    truncate(expression->type->size, expression->type->is_signed);
    emit("  push %%rax");
    return;
  case EXPRESSION_WRAP:
    // Push the tag on top of the value.
    generate_expression(expression->operand);
    emit("  push $1");
    return;
  case EXPRESSION_TAG:
    // Keep only the tag, dropping the value beneath it.
    generate_expression(expression->operand);
    emit("  pop %%rax");
    if (expression->operand->type->size > 8)
      emit("  add $%" PRId64 ", %%rsp", align(expression->operand->type->size, 8) - 8);
    emit("  push %%rax");
    return;
  case EXPRESSION_LENGTH:
    // Drop the slice's pointer, leaving just its length.
    generate_expression(expression->operand);
    emit("  add $8, %%rsp");
    return;
  case EXPRESSION_SYSCALL: {
    static const char* registers[] = { "%rax", "%rdi", "%rsi", "%rdx", "%r10", "%r8", "%r9" };
    size_t count = expression->arguments.count;
    for (size_t i = 0; i < count; i++)
      generate_expression(expression->arguments.items[i]);
    while (count > 0)
      emit("  pop %s", registers[--count]);
    emit("  syscall");
    emit("  push %%rax");
    return;
  }
  case EXPRESSION_SLICE:
    // Same layout as a string literal: the length, with the address on top.
    generate_expression(expression->arguments.items[1]);
    generate_expression(expression->arguments.items[0]);
    return;

  case EXPRESSION_UNWRAP:
  case EXPRESSION_TRY:
    // Pop the tag, leaving the value. On null, unwrapping crashes and trying returns null.
    generate_expression(expression->operand);
    emit("  pop %%rax");
    emit("  test %%rax, %%rax");
    emit("  jnz 1f");
    if (expression->kind == EXPRESSION_UNWRAP) {
      emit("  ud2");
    } else {
      emit("  mov %%rax, %" PRId64 "(%%rbp)", expression->function->return_offset);
      emit("  jmp .L.return.%s", expression->function->name);
    }
    emit("1:");
    return;
  case EXPRESSION_CALL: {
    // Reserve the return value's slot.
    if (expression->type->size > 0)
      emit("  sub $%" PRId64 ", %%rsp", align(expression->type->size, 8));
    int64_t stack_size = 0;
    for (size_t i = 0; i < expression->arguments.count; i++) {
      Expression* argument = expression->arguments.items[i];
      generate_expression(argument);
      stack_size += align(argument->type->size, 8);
    }
    emit("  call %s", expression->function->name);
    if (stack_size > 0)
      emit("  add $%" PRId64 ", %%rsp", stack_size);
    return;
  }

  case EXPRESSION_NEGATE:
    generate_expression(expression->operand);
    emit("  pop %%rax");
    emit("  neg %%rax");
    truncate(expression->type->size, expression->type->is_signed);
    emit("  push %%rax");
    return;
  case EXPRESSION_ADDRESS:
    generate_address(expression->operand);
    return;

  case EXPRESSION_ADD:
  case EXPRESSION_SUBTRACT:
  case EXPRESSION_MULTIPLY:
  case EXPRESSION_DIVIDE:
    generate_expression(expression->left);
    generate_expression(expression->right);
    emit("  pop %%rdi");
    emit("  pop %%rax");
    bool is_signed = expression->left->type->is_signed;
    switch (expression->kind) {
    case EXPRESSION_ADD: emit("  add %%rdi, %%rax"); break;
    case EXPRESSION_SUBTRACT: emit("  sub %%rdi, %%rax"); break;
    case EXPRESSION_MULTIPLY: emit("  imul %%rdi, %%rax"); break;
    case EXPRESSION_DIVIDE: emit(is_signed ? "  cqo\n  idiv %%rdi" : "  xor %%edx, %%edx\n  div %%rdi"); break;
    default: unreachable();
    }
    truncate(expression->type->size, expression->type->is_signed);
    emit("  push %%rax");
    return;

  case EXPRESSION_EQUAL:
  case EXPRESSION_NOT_EQUAL:
  case EXPRESSION_LESS:
  case EXPRESSION_LESS_EQUAL:
  case EXPRESSION_GREATER:
  case EXPRESSION_GREATER_EQUAL: {
    generate_expression(expression->left);
    generate_expression(expression->right);
    emit("  pop %%rdi");
    emit("  pop %%rax");
    emit("  cmp %%rdi, %%rax");
    bool is_signed = expression->left->type->is_signed;
    switch (expression->kind) {
    case EXPRESSION_EQUAL: emit("  sete %%al"); break;
    case EXPRESSION_NOT_EQUAL: emit("  setne %%al"); break;
    case EXPRESSION_LESS: emit(is_signed ? "  setl %%al" : "  setb %%al"); break;
    case EXPRESSION_LESS_EQUAL: emit(is_signed ? "  setle %%al" : "  setbe %%al"); break;
    case EXPRESSION_GREATER: emit(is_signed ? "  setg %%al" : "  seta %%al"); break;
    case EXPRESSION_GREATER_EQUAL: emit(is_signed ? "  setge %%al" : "  setae %%al"); break;
    default: unreachable();
    }
    emit("  movzbl %%al, %%eax");
    emit("  push %%rax");
    return;
  }
  }
}

static void generate_statement(Function* function, Statement* statement) {
  switch (statement->kind) {
  case STATEMENT_BLOCK:
    for (size_t i = 0; i < statement->statements.count; i++)
      generate_statement(function, statement->statements.items[i]);
    return;
  case STATEMENT_RETURN:
    if (statement->expression != nullptr) {
      generate_expression(statement->expression);
      for (int64_t offset = 0; offset < align(statement->expression->type->size, 8); offset += 8) {
        emit("  pop %%rax");
        emit("  mov %%rax, %" PRId64 "(%%rbp)", function->return_offset + offset);
      }
    }
    emit("  jmp .L.return.%s", function->name);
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
    // Drop ignored expression values.
    if (statement->expression->type->size > 0)
      emit("  add $%" PRId64 ", %%rsp", align(statement->expression->type->size, 8));
    return;
  case STATEMENT_IF: {
    size_t id = label_count++;
    generate_expression(statement->expression);
    emit("  pop %%rax");
    emit("  test %%rax, %%rax");
    emit("  jz .L.else.%zu", id);
    generate_statement(function, statement->then);
    emit("  jmp .L.end.%zu", id);
    emit(".L.else.%zu:", id);
    if (statement->otherwise != nullptr)
      generate_statement(function, statement->otherwise);
    emit(".L.end.%zu:", id);
    return;
  }
  case STATEMENT_WHILE: {
    size_t id = label_count++;
    emit(".L.loop.%zu:", id);
    generate_expression(statement->expression);
    emit("  pop %%rax");
    emit("  test %%rax, %%rax");
    emit("  jz .L.end.%zu", id);
    size_t outer_loop_id = current_loop_id;
    current_loop_id = id;
    generate_statement(function, statement->then);
    current_loop_id = outer_loop_id;
    emit("  jmp .L.loop.%zu", id);
    emit(".L.end.%zu:", id);
    return;
  }
  case STATEMENT_BREAK:
    emit("  jmp .L.end.%zu", current_loop_id);
    return;
  case STATEMENT_CONTINUE:
    emit("  jmp .L.loop.%zu", current_loop_id);
    return;
  }
}

static void generate_function(Function* function) {
  emit("  .text");
  emit("  .globl %s", function->name);
  emit("  .type %s, @function", function->name);
  emit("%s:", function->name);
  emit("  push %%rbp");
  emit("  mov %%rsp, %%rbp");

  int64_t offset = 16;
  for (size_t i = function->parameters.count; i-- > 0;) {
    Variable* parameter = function->parameters.items[i];
    parameter->offset = offset;
    offset += align(parameter->type->size, 8);
  }
  function->return_offset = offset;
  int64_t stack_size = 0;
  for (size_t i = 0; i < function->locals.count; i++) {
    Variable* local = function->locals.items[i];
    stack_size += align(local->type->size, 8);
    local->offset = -stack_size;
  }
  if (stack_size > 0)
    emit("  sub $%" PRId64 ", %%rsp", stack_size);

  generate_statement(function, function->body);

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

  for (size_t i = 0; i < program->functions.count; i++) {
    generate_function(program->functions.items[i]);
  }
}
