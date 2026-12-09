#ifndef ASM_H
#define ASM_H

#include "lexer.h"
#include "parser.h"

#include <stdio.h>
#include <stdlib.h>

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

AsmProgram* get_asm_ast(Program* c_ast);
void free_asm_ast(AsmProgram* program);

#endif