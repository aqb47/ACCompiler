#ifndef ASM_H
#define ASM_H

#include "lexer.h"
#include "parser.h"
#include "tac.h"
#include "da.h"

#include <stdio.h>
#include <stdlib.h>

typedef enum {
    E, // equal
    NE, // not equal
    L, // less than
    LE, // less than or equal
    G, // greater than
    GE // greater than or equal
} ConditionCode;

typedef enum {
    AX,
    DX,

    // scratch registers
    R10,
    R11,
    CX
} RegType;

typedef enum {
    OP_IMM,
    OP_REG, // actual registers
    OP_PSEUDO, // pseudoregisters
    OP_STACK, // memory adresses
    OP_ERR
} AsmOperandType;

typedef enum {
    INSTRUCTION_MOV,
    INSTRUCTION_RET,
    INSTRUCTION_UNARY,
    INSTRUCTION_BINARY,
    INSTRUCTION_CMP,
    INSTRUCTION_JMP,
    INSTRUCTION_JMPCC,
    INSTRUCTION_SETCC,
    INSTRUCTION_LABEL,
    INSTRUCTION_IDIV,
    INSTRUCTION_CDQ,
    INSTRUCTION_ALLOCATESTACK
} AsmInstructionType;

typedef struct {
    AsmOperandType type;

    union {
        int val;
        char identifier[TOKEN_IDENTIFIER_LENGTH];
        int stack_adress; // A negative integer, representing how many bytes away a memory adress is from rbp
        RegType reg_type;
    };
} AsmOperand;

typedef struct {
    AsmInstructionType type;

    union {
        struct {
            AsmOperand src;
            AsmOperand dst;
        } mov;

        int bytes; // For stack allocation

        struct {
            UnopType op;
            AsmOperand dst;
        } unop;

        struct {
            BinopType op; // No BINOP_MOD, BINOP_DIV
            AsmOperand src;
            AsmOperand dst; // dst = op(dst, src)
        } binop;

        AsmOperand divisor; // For idiv

        struct {
            AsmOperand src;
            AsmOperand dst;
        } cmp;

        struct {
            char identifier[TOKEN_IDENTIFIER_LENGTH];
        } label;

        struct {
            char identifier[TOKEN_IDENTIFIER_LENGTH];
        } jmp;

        struct {
            ConditionCode cc;
            char identifier[TOKEN_IDENTIFIER_LENGTH];
        } jmp_cc;

        struct {
            ConditionCode cc;
            AsmOperand operand;
        } set_cc;
    };
} AsmInstruction;

DA_DEFINE(AsmInstruction, AsmInstructionArray)

typedef struct {
    char name[TOKEN_IDENTIFIER_LENGTH];
    AsmInstructionArray instructions;
} AsmFunction;

typedef struct {
    AsmFunction* function;
} AsmProgram;

AsmProgram* get_asm_ast(TacProgram* tac_ast); 
void pretty_print_asm(AsmProgram* program);
void free_asm_ast(AsmProgram* program);

#endif