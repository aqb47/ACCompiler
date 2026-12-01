#ifndef PARSER_H
#define PARSER_H

#include "lexer.h"

#include <stdio.h>
#include <stdlib.h>

typedef enum {
    EXP_CONST,
    EXP_VAR
} ExpressionType;

typedef struct {
    ExpressionType type;
    
    union {
        int constant;
    };
} Expression;

typedef enum {
    STATEMENT_RETURN
} StatementType;

typedef struct {
    StatementType type;

    union {
        struct {
            Expression* value;
        } ret;
    };
} Statement;

typedef struct {
    char name[TOKEN_IDENTIFIER_LENGTH];
    Statement* body;
} Function;

typedef struct {
    Function* function;
} Program;

// How to use ->
//     TokArray list;
//
//     TokArray_init(&list);
//     get_token_list(&list, "test.c");
//
//     Program* ast;
//     ast = get_ast(&list);
//     if (ast == NULL) {
//         free(list.arr);
//         return 1;
//     }
//
//     free(list.arr);
//     free_ast(ast);
Program* get_ast(TokArray* tokens);
void pretty_print(Program* program);
void free_ast(Program* program);

#endif