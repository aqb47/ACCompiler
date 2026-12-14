#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <unistd.h>
#include <sys/wait.h>

#include "../include/lexer.h"
#include "../include/parser.h"
#include "../include/tac.h"
#include "../include/asm.h"
#include "../include/emit.h"

static int is_option(char* str) {
    return str[0] == '-' && str[1] == '-';
}

// Returns malloc'd path with extension replaced by extension (ext). Removes extension if ext is \0
static char* with_ext(char* path, char* ext) {
    char* out = NULL;
    int len;

    char* slash = strrchr(path, '/');
    char* dot = strrchr(path, '.');

    // No extension
    if (dot == NULL) return out;

    // Last dot is in a folder name
    if (slash != NULL && dot < slash) return out;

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
    // Since we're using 'goto' for cleanup
    int return_code = 0;

    char* input_path = NULL;

    // Options
    int lex = 0, parse = 0, codegen = 0, tac = 0, assemble = 0, print = 0;

    // Go through all arguments
    for (int idx = 1; idx < argc; idx++) {
        // Check for options
        if (strcmp(argv[idx], "--lex") == 0) lex = 1;
        else if (strcmp(argv[idx], "--parse") == 0) parse = 1;
        else if (strcmp(argv[idx], "--codegen") == 0) codegen = 1;
        else if (strcmp(argv[idx], "--tac") == 0 || strcmp(argv[idx], "--tacky") == 0) tac = 1;
        else if (strcmp(argv[idx], "--print") == 0) print = 1;
        else if (strcmp(argv[idx], "-S") == 0) assemble = 1;
        else if (is_option(argv[idx])) {
            fprintf(stderr, "Error: Unrecognized option %s\n", argv[idx]);
            return 3;
        }
        
        // Get file path
        else if (input_path == NULL) input_path = argv[idx];

        // If we already have it
        else {
            fprintf(stderr, "Error: Unexpected argument %s\n", argv[idx]);
            return 1;
        }
    }

    if (input_path == NULL) {
        fprintf(stderr, "Error: Usage: %s [--option] file.c\n", argv[0]);
        return 1;
    }

    // Paths
    char* preprocess_path = with_ext(input_path, ".i");
    char* asm_path = with_ext(input_path, ".s");
    char* exe_path = with_ext(input_path, "");

    // Check if paths are valid
    if (preprocess_path == NULL || asm_path == NULL || exe_path == NULL) {
        fprintf(stderr, "Error: File '%s' does not exist\n", input_path);

        return_code = 2;
        goto cleanup;
    }

    // gcc commands
    char* preprocess_command[] = {
        "gcc", "-E", "-P", input_path, "-o", preprocess_path, NULL
    };
    char* asm_command[] = {"gcc", asm_path, "-o", exe_path, NULL};

    // 1. Preprocess (creates '.i' file)
    int preprocess_exit_code = run(preprocess_command);

    if (preprocess_exit_code != 0) {
        return_code = 4;
        goto cleanup;
    }

    // 2. Compile (creates '.s' file)

    // Generate token list
    Lexer lexer;
    if (Lexer_init(&lexer) || get_token_list(&lexer, preprocess_path)) {
        unlink(preprocess_path);
        
        free(lexer.tokens.arr);

        return_code = 5;
        goto cleanup;
    }

    // No need for the '.i' file anymore
    unlink(preprocess_path);

    // For stopping after lexing
    if (lex) {
        if (print) print_token_list(lexer.tokens);
        
        free(lexer.tokens.arr);

        goto cleanup;
    }

    // Generate abstract syntax tree (AST)
    Program* ast;
    ast = get_ast(&lexer);
    if (ast == NULL) {
        free(lexer.tokens.arr);

        return_code = 5;
        goto cleanup;
    }

    // For stopping after parsing
    if (parse) {
        if (print) pretty_print(ast);
        
        free(lexer.tokens.arr);
        free_ast(ast);

        goto cleanup;
    } 

    // Generate TAC AST (intermediate representation)
    TacProgram* tac_ast;
    tac_ast = get_tac_ast(ast);
    if (tac_ast == NULL) {
        free(lexer.tokens.arr);
        free_ast(ast);

        return_code = 6;
        goto cleanup;
    }

    // For stopping after TAC generation
    if (tac) {
        if (print) pretty_print_tac(tac_ast);

        free(lexer.tokens.arr);
        free_ast(ast);
        free_tac_ast(tac_ast);

        goto cleanup;
    }

    // Generate assembly AST
    AsmProgram* asm_ast;
    asm_ast = get_asm_ast(tac_ast);
    if (asm_ast == NULL) {
        free(lexer.tokens.arr);
        free_ast(ast);
        free_tac_ast(tac_ast);

        return_code = 7;
        goto cleanup;
    }

    // For stopping after code generation
    if (codegen) {
        if (print) pretty_print_asm(asm_ast);

        free(lexer.tokens.arr);
        free_ast(ast);
        free_tac_ast(tac_ast);
        free_asm_ast(asm_ast);

        goto cleanup;
    } 

    // Emit assembly code
    if (emit_assembly(asm_ast, asm_path)) {
        free(lexer.tokens.arr);
        free_ast(ast);
        free_tac_ast(tac_ast);
        free_asm_ast(asm_ast);

        return_code = 8;
        goto cleanup;
    }         

    free(lexer.tokens.arr);
    free_ast(ast);
    free_tac_ast(tac_ast);
    free_asm_ast(asm_ast);

    // For stopping after making .s file
    if (assemble) goto cleanup;

    // 3. Assemble and link (creates executable)
    int asm_return_code = run(asm_command);
    unlink(asm_path);

    if (asm_return_code != 0) {
        return_code = 9;
        goto cleanup;
    }

    cleanup:
    free(preprocess_path);
    free(asm_path);
    free(exe_path);

    return return_code;
}