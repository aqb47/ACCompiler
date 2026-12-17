#ifndef PARSER_H
#define PARSER_H

#include "lexer.h"

#include <stdio.h>
#include <stdlib.h>

// Data structures for C AST
typedef struct Expression Expression;
typedef struct Unop Unop;
typedef struct Binop Binop;

typedef enum {
    EXP_CONST,
    EXP_UNOP,
    EXP_BINOP
} ExpressionType;

struct Expression {
    ExpressionType type;
    
    union {
        int constant;
        Unop* unop;
        Binop* binop;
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
    BINOP_ADD,
    BINOP_SUB,
    BINOP_MUL,
    BINOP_DIV,
    BINOP_MOD,
    BINOP_OR,
    BINOP_AND,
    BINOP_XOR,
    BINOP_LSHIFT,
    BINOP_RSHIFT
} BinopType;

struct Binop {
    BinopType type;
    Expression* lhs;
    Expression* rhs;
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

Program* get_ast(Lexer* lexer);
void pretty_print(Program* program);
void free_ast(Program* program);

#endif