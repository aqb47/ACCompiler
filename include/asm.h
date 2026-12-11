#ifndef ASM_H
#define ASM_H

#include "lexer.h"
#include "parser.h"

#include <stdio.h>
#include <stdlib.h>

typedef enum {
    OP_IMM,
    OP_REG
} AsmOperandType;

typedef enum {
    INSTRUCTION_MOV,
    INSTRUCTION_RET
} AsmInstructionType;

typedef struct {
    AsmOperandType type;

    union {
        int val;
    };
} AsmOperand;

typedef struct {
    AsmInstructionType type;

    union {
        struct {
            AsmOperand src;
            AsmOperand dst;
        } Mov;
    };
} AsmInstruction;

typedef struct {
    AsmInstruction* arr;
    int size;
    int capacity;
} AsmInstructionArray;

typedef struct {
    char name[TOKEN_IDENTIFIER_LENGTH];
    AsmInstructionArray instructions;
} AsmFunction;

typedef struct {
    AsmFunction* function;
} AsmProgram;

AsmProgram* get_asm_ast(Program* c_ast);
void free_asm_ast(AsmProgram* program);

#endif