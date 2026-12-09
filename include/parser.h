#ifndef PARSER_H
#define PARSER_H

#include "lexer.h"

#include <stdio.h>
#include <stdlib.h>

// Data structures for C AST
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

Program* get_ast(TokArray* tokens);
void pretty_print(Program* program);
void free_ast(Program* program);

#endif