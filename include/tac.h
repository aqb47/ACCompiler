#ifndef TAC_H
#define TAC_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "da.h"
#include "parser.h"
#include "lexer.h"

typedef enum {
    TACINSTRUCTION_RETURN,
    TACINSTRUCTION_UNARY,
    TACINSTRUCTION_BINARY,
    TACINSTRUCTION_COPY,
    TACINSTRUCTION_JUMP,
    TACINSTRUCTION_JUMPIFZERO,
    TACINSTRUCTION_JUMPIFNOTZERO,
    TACINSTRUCTION_LABEL,
} TacInstructionType;

typedef enum {
    TACVAL_CONST,
    TACVAL_VAR,
    TACVAL_ERR
} TacValType;

typedef struct {
    TacValType type;

    union {
        int val;
        char name[TOKEN_IDENTIFIER_LENGTH];
    };
} TacVal;

typedef struct {
    TacInstructionType type;

    union {
        // For return
        TacVal val;

        // For unary
        struct {
            UnopType op;

            TacVal src;
            TacVal dst;
        } unop;

        // For binary
        struct {
            BinopType op;

            TacVal src1;
            TacVal src2;
            TacVal dst;
        } binop;

        // For copy
        struct {
            TacVal src;
            TacVal dst;
        } copy;

        // For unconditional jump
        struct {
            char identifier[TOKEN_IDENTIFIER_LENGTH];
        } unconditional_jump;

        // For conditional jump
        struct {
            TacVal condition;
            char identifier[TOKEN_IDENTIFIER_LENGTH];
        } conditional_jump;

        // For label
        struct {
            char identifier[TOKEN_IDENTIFIER_LENGTH];
        } label;
    };
} TacInstruction;

DA_DEFINE(TacInstruction, TacInstructionArray)

typedef struct {
    char name[TOKEN_IDENTIFIER_LENGTH];
    TacInstructionArray instructions;
} TacFunction;

typedef struct {
    TacFunction* function;
} TacProgram;

TacProgram* get_tac_ast(Program* c_ast);
void pretty_print_tac(TacProgram* program);
void free_tac_ast(TacProgram* program);

#endif