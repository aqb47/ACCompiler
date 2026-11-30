#ifndef PARSER_H
#define PARSER_H

#include "parser.h"
#include "lexer.h"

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
    Function* functions;
} Program;

int get_ast(Program* program, TokArray* tokens);

#endif