#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../include/tac.h"
#include "../include/da.h"

static int temp_var_count = 0;

// Prototypes
static TacFunction* get_tac_function(Function* c_function);
static int get_tac_instructions(TacInstructionArray* instructions, Statement* c_statement);
static TacVal emit_tac(TacInstructionArray* instructions, Expression* c_exp);

static void generate_temp_name(TacVal* dst_tacval);

static void pretty_print_tac_instructions(TacInstructionArray instructions);
static void pretty_print_tac_val(TacVal val);

void free_tac_ast(TacProgram* program) {
    free(program->function->instructions.arr);
    free(program->function);
    free(program);
}

// Generate temporary destination variable name sequentially in form tmp.0, tmp.1, tmp.2 ... and put it inside the input variable
static void generate_temp_name(TacVal* dst_tacval) {
    sprintf(dst_tacval->name, "tmp.%d", temp_var_count);
    temp_var_count++;
}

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
        case(STATEMENT_RETURN): { 
            TacVal return_val = emit_tac(instructions, c_statement->ret.value);

            if (return_val.type == TACVAL_ERR) {
                fprintf(stderr, "Error: TAC Emission failed\n");
                free(instructions->arr);
                return 2;
            }

            if (TacInstructionArray_append(instructions, (TacInstruction) {.type = TACINSTRUCTION_RETURN, .val = return_val})) {
                free(instructions->arr);
                return 3;
            }
        }
    }

    return 0;
}

static TacVal emit_tac(TacInstructionArray* instructions, Expression* c_exp) {
    switch(c_exp->type) {
        // If expression is a constant, no instruction
        case(EXP_CONST): {
            return (TacVal) {.type = TACVAL_CONST, .val = c_exp->constant};
        }
        
        // If expression is a unary operation
        case(EXP_UNOP): {
            // Innermost first
            TacVal src = emit_tac(instructions, c_exp->unop->value);
            if (src.type == TACVAL_ERR) {
                return (TacVal) {.type = TACVAL_ERR};
            }

            // Destination variable (tmp.0, tmp.1 etc.)
            TacVal dst = {.type = TACVAL_VAR};
            generate_temp_name(&dst);

            // Add instruction
            TacInstruction instr = {.type = TACINSTRUCTION_UNARY, .unop.op = c_exp->unop->type, .unop.src = src, .unop.dst = dst};
            if (TacInstructionArray_append(instructions, instr)) {
                fprintf(stderr, "Error: Could not add instruction to TAC instruction array for unary operation\n");
                return (TacVal) {.type = TACVAL_ERR};
            }

            return dst;
        }

        // If expression is a binary operation
        case(EXP_BINOP): {
            // Two sources
            TacVal src1 = emit_tac(instructions, c_exp->binop->lhs);
            if (src1.type == TACVAL_ERR) {
                return (TacVal) {.type = TACVAL_ERR};
            }

            TacVal src2 = emit_tac(instructions, c_exp->binop->rhs);
            if (src2.type == TACVAL_ERR) {
                return (TacVal) {.type = TACVAL_ERR};
            }

            // Destination variable
            TacVal dst = {.type = TACVAL_VAR};
            generate_temp_name(&dst);

            // Add instruction
            TacInstruction instr = {.type = TACINSTRUCTION_BINARY, .binop.op = c_exp->binop->type, .binop.src1 = src1, .binop.src2 = src2, .binop.dst = dst};
            if (TacInstructionArray_append(instructions, instr)) {
                fprintf(stderr, "Error: Could not add instruction to TAC instruction array for binary operation\n");
                return (TacVal) {.type = TACVAL_ERR};
            }

            return dst;
        }
    }

    return (TacVal) {.type = TACVAL_ERR};
}

static void pretty_print_tac_val(TacVal val) {
    switch(val.type) {
        case(TACVAL_CONST): printf("%d", val.val); break;
        case(TACVAL_VAR): printf("%s", val.name); break;
        case(TACVAL_ERR): printf("ERR"); break;
    }
}

static void pretty_print_tac_instructions(TacInstructionArray instructions) {
    for (int i = 0; i < instructions.size; i++) {
        switch(instructions.arr[i].type) {
            case(TACINSTRUCTION_UNARY):
                pretty_print_tac_val(instructions.arr[i].unop.dst);
                
                printf("=");
                
                switch(instructions.arr[i].unop.op) {
                    case(UNOP_COMPLEMENT): printf("Complement("); break;
                    case(UNOP_NEGATE): printf("Negate("); break;
                }
                
                pretty_print_tac_val(instructions.arr[i].unop.src);
                printf(");");

                break;
            
            case(TACINSTRUCTION_BINARY):
                pretty_print_tac_val(instructions.arr[i].binop.dst);
                
                printf("=");
                
                switch(instructions.arr[i].binop.op) {
                    case(BINOP_ADD): printf("Add("); break;
                    case(BINOP_SUB): printf("Subtract("); break;
                    case(BINOP_MUL): printf("Multiply("); break;
                    case(BINOP_DIV): printf("Divide("); break;
                    case(BINOP_MOD): printf("Modulus("); break;
                    case(BINOP_AND): printf("And("); break;
                    case(BINOP_OR): printf("Or("); break;
                    case(BINOP_XOR): printf("Xor("); break;
                    case(BINOP_LSHIFT): printf("LShift("); break;
                    case(BINOP_RSHIFT): printf("RShift("); break;
                }
                
                pretty_print_tac_val(instructions.arr[i].binop.src1);
                printf(",");
                pretty_print_tac_val(instructions.arr[i].binop.src2);

                printf(");");

                break;
            
            case(TACINSTRUCTION_RETURN):
                printf("Return ");

                pretty_print_tac_val(instructions.arr[i].val);

                printf(";");

                break;
        }
    }
}

void pretty_print_tac(TacProgram* program) {
    printf("Program(\n");
    printf("\tFunction(\n");
    printf("\t\tname='%s'\n", program->function->name);
    printf("\t\tbody=("); pretty_print_tac_instructions(program->function->instructions); printf(")\n");
    printf("\t)\n");
    printf(")\n");
}