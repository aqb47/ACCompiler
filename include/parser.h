#ifndef PARSER_H
#define PARSER_H

#include "lexer.h"

#include <stdio.h>
#include <stdlib.h>

// Data structures for C AST
typedef struct Expression Expression;
typedef struct Unop Unop;

typedef enum {
    EXP_CONST,
    EXP_UNOP
} ExpressionType;

struct Expression {
    ExpressionType type;
    
    union {
        int constant;
        Unop* unop;
    };
};

typedef enum {
    UNOP_COMPLEMENT,
    UNOP_NEGATE
} UnopType;

struct Unop {
    UnopType type;
    Expression* value;
};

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