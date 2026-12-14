#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../include/tac.h"

static int temp_var_count = 0;

// Prototypes
static TacFunction* get_tac_function(Function* c_function);
static int get_tac_instructions(TacInstructionArray* instructions, Statement* c_statement);
static TacVal emit_tac(TacInstructionArray* instructions, Expression* c_exp);

static int TacInstructionArray_init(TacInstructionArray* instructions);
static int TacInstructionArray_append(TacInstructionArray* instructions, TacInstruction instruction);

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

// TODO: Replace the 3 dynamic array types which are functionally the same with a repeatable macro or something
static int TacInstructionArray_init(TacInstructionArray* instructions) {
    instructions->arr = malloc(sizeof(TacInstruction));
    if (instructions->arr == NULL) {
        return 1;
    }

    instructions->size = 0;
    instructions->capacity = 1;

    return 0;
}

static int TacInstructionArray_append(TacInstructionArray* instructions, TacInstruction instruction) {
    if (instructions->size >= instructions->capacity) {
        TacInstruction* temp = realloc(instructions->arr, sizeof(TacInstruction) * 2 * instructions->capacity);
        if (temp == NULL) {
            return 1;         
        }

        instructions->capacity *= 2;

        instructions->arr = temp;
    }

    instructions->arr[instructions->size] = instruction;
    (instructions->size)++;

    return 0;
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
                free(instructions->arr);
                return (TacVal) {.type = TACVAL_ERR};
            }

            // Destination variable (tmp.0, tmp.1 etc.)
            TacVal dst = {.type = TACVAL_VAR};
            generate_temp_name(&dst);

            // Add instruction
            TacInstruction instr = {.type = TACINSTRUCTION_UNARY, .unop.op = c_exp->unop->type, .unop.src = src, .unop.dst = dst};
            if (TacInstructionArray_append(instructions, instr)) {
                free(instructions->arr);
                return (TacVal) {.type = TACVAL_ERR};
            }

            return dst;
        }
    }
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