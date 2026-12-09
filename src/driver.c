#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <unistd.h>
#include <sys/wait.h>

#include "../include/lexer.h"
#include "../include/parser.h"

static int is_option(char* str) {
    return str[0] == '-' && str[1] == '-';
}

// Returns malloc'd path with extension replaced by extension (ext). Removes extension if ext is \0
static char* with_ext(char* path, char* ext) {
    char* out = NULL;
    int len;

    char* slash = strrchr(path, '/');
    char* dot = strrchr(path, '.');

    // Last dot is in a folder name
    if (dot - slash < 0) return out;

    // No extension
    if (dot == NULL) return out;

    len = strlen(path) - strlen(dot) + strlen(ext);
    
    out = malloc(sizeof(char) * (len + 1));
    if (out == NULL) return out;

    strncpy(out, path, strlen(path) - strlen(dot));

    for (int idx = strlen(path) - strlen(dot), ext_idx = 0; idx <= len; idx++, ext_idx++) {
        out[idx] = ext[ext_idx];
    }

    return out;
}

// Run a command represented by a null-terminated array of strings
int run(char* command[]) {
    // Create new child process
    pid_t pid = fork();

    // If fork() fails
    if (pid == -1) {
        _exit(EXIT_FAILURE);
    }
    else if (pid == 0) {
        execvp(command[0], command);

        // This will only run if execvp() fails
        _exit(EXIT_FAILURE);
    }
    else {
        int status;

        // Wait for child process to finish
        if (waitpid(pid, &status, 0) == -1) {
            _exit(EXIT_FAILURE);
        }

        // Return code of preprocessing stage
        if (WIFEXITED(status)) return WEXITSTATUS(status);
    }

    return -1;
}

int main(int argc, char* argv[]) {
    if (argc < 2) {
        fprintf(stderr, "Error: Usage: %s file.c --option\n", argv[0]);
        return 1;
    }

    // Paths
    char* preprocess_path = with_ext(argv[1], ".i");
    char* asm_path = with_ext(argv[1], ".s");
    char* exe_path = with_ext(argv[1], "");

    // Check if paths are valid
    if (preprocess_path == NULL || asm_path == NULL || exe_path == NULL) {
        fprintf(stderr, "Error: File %s does not exist\n", argv[0]);

        free(preprocess_path);
        free(asm_path);
        free(exe_path);

        return 2;
    }

    // gcc commands
    char* preprocess_command[] = {"gcc", "-E", "-P", argv[1], "-o", preprocess_path, NULL};
    char* asm_command[] = {"gcc", asm_path, "-o", exe_path, NULL};

    // Options for now
    int lex = 0, parse = 0, codegen = 0, assemble = 0;

    // --lex / --parse / --codegen
    if (argc > 2 && is_option(argv[2])) {
        if (strcmp(argv[2], "--lex") == 0) lex = 1;
        else if (strcmp(argv[2], "--parse") == 0) parse = 1;
        else if (strcmp(argv[2], "--codegen") == 0) codegen = 1;
        else if (strcmp(argv[2], "--S") == 0) assemble = 1;
        else {
            fprintf(stderr, "Error: Unrecognized option %s\n", argv[2]);

            return 3;
        }
    }

    // 1. Preprocess (creates '.i' file)
    int preprocess_exit_code = run(preprocess_command);

    if (preprocess_exit_code != 0) {
        free(preprocess_path);
        free(asm_path);
        free(exe_path);

        return 4;
    }

    // 2. Compile (creates '.s' file)

    // Generate token list
    TokArray list;
    TokArray_init(&list);
    get_token_list(&list, preprocess_path);

    unlink(preprocess_path);

    // For stopping after lexing
    if (lex) {
        free(list.arr);

        free(preprocess_path);
        free(asm_path);
        free(exe_path);

        return 0;
    }

    // Generate abstract syntax tree (AST)
    Program* ast;
    ast = get_ast(&list);
    if (ast == NULL) {
        free(list.arr);

        free(preprocess_path);
        free(asm_path);
        free(exe_path);
        return 5;
    }

    // For stopping after parsing
    if (parse) {
        free(list.arr);
        free_ast(ast);

        free(preprocess_path);
        free(asm_path);
        free(exe_path);

        return 0; 
    } 

    // Generate assembly AST
    AsmProgram* asm_ast;
    asm_ast = get_asm_ast(ast);
    if (asm_ast == NULL) {
        free(list.arr);
        free_ast(ast);

        free(preprocess_path);
        free(asm_path);
        free(exe_path);
        return 6;
    }

    // For stopping after code generation
    if (codegen) {
        free(list.arr);
        free_ast(ast);
        free_asm_ast(asm_ast);

        free(preprocess_path);
        free(asm_path);
        free(exe_path);

        return 0; 
    } 

    // Emit assembly code
    emit_assembly(asm_ast, asm_path);         

    free(list.arr);
    free_ast(ast);
    free_asm_ast(asm_ast);

    // For stopping after making .s file
    if (assemble) {
        free(preprocess_path);
        free(asm_path);
        free(exe_path);

        return 0; 
    }

    // 3. Assemble and link (creates executable)
    int asm_return_code = run(asm_command);
    unlink(asm_path);

    if (asm_return_code != 0) {
        free(preprocess_path);
        free(asm_path);
        free(exe_path);

        return 7;
    }

    free(preprocess_path);
    free(asm_path);
    free(exe_path);

    return 0;
}