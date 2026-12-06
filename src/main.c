#define _POSIX_C_SOURCE 200809L

#include <assert.h>
#include <errno.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdnoreturn.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#include "checker.h"
#include "generator.h"
#include "lexer.h"
#include "parser.h"
#include "util.h"

int main(int argc, char** argv) {
  // Parse arguments
  char* input_path = nullptr;
  char* output_path = nullptr;
  bool generate_only = false;
  for (int i = 1; i < argc; i++) {
    if (!strcmp(argv[i], "-S")) {
      generate_only = true;
    } else if (!strcmp(argv[i], "-o")) {
      if (i + 1 == argc) {
        error("option %s requires a value", argv[i]);
      }
      output_path = argv[++i];
    } else if (argv[i][0] == '-' && argv[i][1] != '\0') {
      error("unknown option %s", argv[i]);
    } else if (input_path != nullptr) {
      error("only one input file is allowed");
    } else {
      input_path = argv[i];
    }
  }
  if (input_path == nullptr) {
    error("no input file");
  }

  // Tokenize, parse, and check
  Program* program = check(parse(tokenize(input_path)));

  // Generate
  if (generate_only) {
    FILE* assembly_output = stdout;
    if (output_path != nullptr) {
      assembly_output = fopen(output_path, "w");
      if (assembly_output == nullptr) {
        error("cannot open output file: %s: %s", output_path, strerror(errno));
      }
    }
    generate(program, assembly_output);
    fclose(assembly_output);
    return 0;
  } else {
    char assembly_path[] = "tc-XXXXXX";
    int assembly_descriptor = mkstemp(assembly_path);
    if (assembly_descriptor == -1)
      error("mkstemp failed: %s", strerror(errno));
    FILE* assembly_output = fdopen(assembly_descriptor, "w");
    generate(program, assembly_output);
    fclose(assembly_output);

    // Assemble and link
    char* command[] = {"cc", "-nostdlib", "-static", "-x", "assembler", assembly_path, "-o", output_path ? output_path : "a.out", NULL};
    pid_t pid = fork();
    if (pid == 0) {
      execvp(command[0], command);
      fprintf(stderr, "exec failed: %s: %s\n", command[0], strerror(errno));
      _exit(127);
    } else {
      int status = 1;
      if (pid == -1 || waitpid(pid, &status, 0) == -1)
        fprintf(stderr, "cannot run %s: %s\n", command[0], strerror(errno));
      unlink(assembly_path);
      return status != 0;
    }
  }
}
