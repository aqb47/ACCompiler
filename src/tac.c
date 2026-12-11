#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../include/tac.h"

// Prototypes
static TacFunction* get_tac_function(Function* c_function);
static int get_tac_instructions(TacInstructionArray* instructions, Statement* c_statement);
static TacVal emit_tac(TacInstructionArray* instructions, Expression* c_exp);

TacProgram* get_tac_ast(Program* c_ast) {
    // Allocate
    TacProgram* program = malloc(sizeof(TacProgram));
    if (program == NULL) {
        fprintf(stderr, "Error: Could not allocate memory for TAC program\n");
        
        return NULL;
    }

    // Get function
    program->function = get_tac_function(c_ast->function);
    if (program->function == NULL) {
        free(program);
        return NULL;
    }

    return program;
}

static TacFunction* get_tac_function(Function* c_function) {
    // Allocate
    TacFunction* function = malloc(sizeof(TacFunction));
    if (function == NULL) {
        fprintf(stderr, "Error: Could not allocate memory for TAC function\n");

        return NULL;
    }

    // Get name of function
    strncpy(function->name, c_function->name, TOKEN_IDENTIFIER_LENGTH);

    // Get body
    if (get_tac_instructions(&function->instructions, c_function->body)) {
        free(function);
        return NULL;
    }

    return function;
}

// Initialize instruction list and get required instructions from expression
static int get_tac_instructions(TacInstructionArray* instructions, Statement* c_statement) {
    if (TacInstructionArray_init(instructions)) {
        fprintf(stderr, "Error: Could not allocate memory for TAC instructions\n");

        return 1;
    }

    switch(c_statement->type) {
        case(STATEMENT_RETURN): 
            TacVal return_val = emit_tac(instructions, c_statement->ret.value);
            if (return_val.type == TACVAL_ERR) {
                free(instructions->arr);
                return 2;
            }

            if (TacInstructionArray_append(instructions, (TacInstruction) {.type = TACINSTRUCTION_RETURN, .val = return_val})) {
                free(instructions->arr);
                return 3;
            }
    }
}

static TacVal emit_tac(TacInstructionArray* instructions, Expression* c_exp) {
    switch(c_exp->type) {
        // If expression is a constant
        case(EXP_CONST):
            TacInstruction const_instr = {.type = TACINSTRUCTION_RETURN, .val = c_exp->constant};
            if (TacInstructionArray_append(instructions, const_instr)) {
                free(instructions->arr);
                return (TacVal) {.type = TACVAL_ERR};
            }

            return (TacVal) {.type = TACVAL_CONST, .val = c_exp->constant};
        
        // If expression is a unary operation
        case(EXP_UNOP):
            TacVal src = emit_tac(instructions, c_exp->unop->value);

            TacVal dst = {.type = TACVAL_VAR};
            generate_temp_name(&dst);

            TacInstruction instr = {.type = TACINSTRUCTION_UNARY, .unop.op = c_exp->unop->type, .unop.src = src, .unop.dst = dst};
            if (TacInstructionArray_append(instructions, dst)) {
                free(instructions->arr);
                return (TacVal) {.type = TACVAL_ERR};
            }

            return dst;
    }
}