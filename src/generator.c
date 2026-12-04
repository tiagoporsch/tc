#include "generator.h"

#include <inttypes.h>
#include <stdarg.h>

#include "util.h"

static FILE* assembly_output;
static Function* current_function;

__attribute__((format(printf, 1, 2)))
static void emit(char *format, ...) {
  va_list arguments;
  va_start(arguments, format);
  vfprintf(assembly_output, format, arguments);
  va_end(arguments);
  fprintf(assembly_output, "\n");
}

static void generate_expression(Expression *expression) {
  switch (expression->kind) {
  case EXPRESSION_LITERAL:
    if (expression->literal->kind != LITERAL_INTEGER) {
      error("expected an integer");
    }
    emit("  movabsq $%" PRId64 ", %%rax", expression->literal->integer);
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
      if (statement->expression != NULL) {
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

  // Prologue
  emit("  push %%rbp");
  emit("  mov %%rsp, %%rbp");

  generate_statement(function->statement);

  // Epilogue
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
