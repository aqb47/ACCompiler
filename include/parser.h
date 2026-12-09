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

// Data structures for Assembly AST
typedef enum {
    OP_IMM,
    OP_REG
} OperandType;

typedef enum {
    INSTRUCTION_MOV,
    INSTRUCTION_RET
} InstructionType;

typedef struct {
    OperandType type;

    union {
        int val;
    };
} Operand;

typedef struct {
    InstructionType type;

    union {
        struct {
            Operand src;
            Operand dst;
        } Mov;
    };
} Instruction;

typedef struct {
    Instruction* arr;
    int size;
    int capacity;
} InstructionArray;

typedef struct {
    char name[TOKEN_IDENTIFIER_LENGTH];
    InstructionArray instructions;
} AsmFunction;

typedef struct {
    AsmFunction* function;
} AsmProgram;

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
//     AsmProgram* asm_ast;
//     asm_ast = get_asm_ast(ast);
//     if (asm_ast == NULL) {
//         free(list.arr);
//         free_ast(ast);
//         return 2;
//     }
//
//     emit_assembly(asm_ast, "test.s");         
//
//     free(list.arr);
//     free_ast(ast);
//     free_asm_ast(asm_ast); 

Program* get_ast(TokArray* tokens);
void pretty_print(Program* program);
void free_ast(Program* program);

AsmProgram* get_asm_ast(Program* c_ast);
void free_asm_ast(AsmProgram* program);

void emit_assembly(AsmProgram* program, const char* path);

#endif