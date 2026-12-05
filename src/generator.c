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

static void push() {
  emit("  push %%rax");
}

static void pop(const char* reg) {
  emit("  pop %s", reg);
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
  case EXPRESSION_VARIABLE:
    emit("  mov %" PRId64 "(%%rbp), %%rax", expression->variable->offset);
    return;
  case EXPRESSION_CALL: {
    size_t count = 0;
    for (Expression* a = expression->arguments; a != nullptr; a = a->next) {
      generate_expression(a);
      push();
      count++;
    }
    emit("  call %.*s", (int) expression->function->name->length, expression->function->name->text);
    if (count > 0) {
      emit("  add $%zu, %%rsp", 8 * count);
    }
    return;
  }
  case EXPRESSION_NEGATE:
    generate_expression(expression->operand);
    emit("  neg %%rax");
    return;
  case EXPRESSION_ADD:
    generate_expression(expression->left);
    push();
    generate_expression(expression->right);
    pop("%rdi");
    emit("  add %%rdi, %%rax");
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
      emit("  jmp .L.return.%.*s", (int) current_function->name->length, current_function->name->text);
      break;
  }
}

static void generate_function(Function* function) {
  current_function = function;

  emit("  .text");
  emit("  .globl %.*s", (int) function->name->length, function->name->text);
  emit("  .type %.*s, @function", (int) function->name->length, function->name->text);
  emit("%.*s:", (int) function->name->length, function->name->text);
  emit("  push %%rbp");
  emit("  mov %%rsp, %%rbp");

  generate_statement(function->statement);

  emit(".L.return.%.*s:", (int) function->name->length, function->name->text);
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
