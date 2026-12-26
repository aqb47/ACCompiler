#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../include/tac.h"
#include "../include/da.h"

static int temp_var_count = 0;
static int and_label_count = 0;
static int or_label_count = 0;

// Prototypes
static TacFunction* get_tac_function(Function* c_function);
static int get_tac_instructions(TacInstructionArray* instructions, BlockItemArray* c_body);

static TacVal emit_tac(TacInstructionArray* instructions, Expression* c_exp);
static TacVal emit_and(TacInstructionArray* instructions, Expression* c_exp_1, Expression* c_exp_2);
static TacVal emit_or(TacInstructionArray* instructions, Expression* c_exp_1, Expression* c_exp_2);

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
    if (get_tac_instructions(&function->instructions, &c_function->body)) {
        free(function);
        return NULL;
    }

    return function;
}

static int get_tac_instructions(TacInstructionArray* instructions, BlockItemArray* c_body) {
    // TODO
}
// Initialize instruction list and get required instructions from expression
// static int get_tac_instructions(TacInstructionArray* instructions, Statement* c_statement) {
//     if (TacInstructionArray_init(instructions)) {
//         fprintf(stderr, "Error: Could not allocate memory for TAC instructions\n");

//         return 1;
//     }

//     switch(c_statement->type) {
//         case(STATEMENT_RETURN): { 
//             TacVal return_val = emit_tac(instructions, c_statement->ret.value);

//             if (return_val.type == TACVAL_ERR) {
//                 fprintf(stderr, "Error: TAC Emission failed\n");
//                 free(instructions->arr);
//                 return 2;
//             }

//             if (TacInstructionArray_append(instructions, (TacInstruction) {.type = TACINSTRUCTION_RETURN, .val = return_val})) {
//                 free(instructions->arr);
//                 return 3;
//             }
//         }
//     }

//     return 0;
// }

static TacVal emit_and(TacInstructionArray* instructions, Expression* c_exp_1, Expression* c_exp_2) {
    // Make false and end labels
    TacInstruction false_label = {.type = TACINSTRUCTION_LABEL};
    sprintf(false_label.label.identifier, "and_false.%d", and_label_count);

    TacInstruction end_label = {.type = TACINSTRUCTION_LABEL};
    sprintf(end_label.label.identifier, "and_end.%d", and_label_count);

    and_label_count++; // Keep increasing this for every 'and' condition

    // Generate instructions for first expression
    TacVal c_exp_1_val = emit_tac(instructions, c_exp_1);
    
    TacInstruction jump_if_zero_1 = {.type = TACINSTRUCTION_JUMPIFZERO, .conditional_jump.condition = c_exp_1_val};
    strncpy(jump_if_zero_1.conditional_jump.identifier, false_label.label.identifier, TOKEN_IDENTIFIER_LENGTH);
    if (TacInstructionArray_append(instructions, jump_if_zero_1)) {
        fprintf(stderr, "Error: Could not add instruction to TAC instruction array for conditional jump\n");
        return (TacVal) {.type = TACVAL_ERR};
    }
    
    // Generate instructions for second instructions
    TacVal c_exp_2_val = emit_tac(instructions, c_exp_2);
    
    TacInstruction jump_if_zero_2 = {.type = TACINSTRUCTION_JUMPIFZERO, .conditional_jump.condition = c_exp_2_val};
    strncpy(jump_if_zero_2.conditional_jump.identifier, false_label.label.identifier, TOKEN_IDENTIFIER_LENGTH);
    if (TacInstructionArray_append(instructions, jump_if_zero_2)) {
        fprintf(stderr, "Error: Could not add instruction to TAC instruction array for conditional jump\n");
        return (TacVal) {.type = TACVAL_ERR};
    }

    // Create result variable
    TacVal result = {.type = TACVAL_VAR};
    generate_temp_name(&result);

    TacInstruction copy_1 = {.type = TACINSTRUCTION_COPY, .copy.src = (TacVal) {.type = TACVAL_CONST, .val = 1}, .copy.dst = result};
    
    TacInstruction jump = {.type = TACINSTRUCTION_JUMP};
    strncpy(jump.unconditional_jump.identifier, end_label.label.identifier, TOKEN_IDENTIFIER_LENGTH);

    TacInstruction copy_0 = {.type = TACINSTRUCTION_COPY, .copy.src = (TacVal) {.type = TACVAL_CONST, .val = 0}, .copy.dst = result};

    if (TacInstructionArray_append(instructions, copy_1) ||
        TacInstructionArray_append(instructions, jump) ||
        TacInstructionArray_append(instructions, false_label) ||
        TacInstructionArray_append(instructions, copy_0) ||
        TacInstructionArray_append(instructions, end_label)) {
        fprintf(stderr, "Error: Could not add instruction to TAC instruction array\n");
        return (TacVal) {.type = TACVAL_ERR};
    }

    return result;
}

static TacVal emit_or(TacInstructionArray* instructions, Expression* c_exp_1, Expression* c_exp_2) {
    // Make true and end labels
    TacInstruction true_label = {.type = TACINSTRUCTION_LABEL};
    sprintf(true_label.label.identifier, "or_true.%d", or_label_count);

    TacInstruction end_label = {.type = TACINSTRUCTION_LABEL};
    sprintf(end_label.label.identifier, "or_end.%d", or_label_count);

    or_label_count++; // Keep increasing this for every 'or' condition

    // Generate instructions for first expression
    TacVal c_exp_1_val = emit_tac(instructions, c_exp_1);
    
    TacInstruction jump_if_not_zero_1 = {.type = TACINSTRUCTION_JUMPIFNOTZERO, .conditional_jump.condition = c_exp_1_val};
    strncpy(jump_if_not_zero_1.conditional_jump.identifier, true_label.label.identifier, TOKEN_IDENTIFIER_LENGTH);
    if (TacInstructionArray_append(instructions, jump_if_not_zero_1)) {
        fprintf(stderr, "Error: Could not add instruction to TAC instruction array for conditional jump\n");
        return (TacVal) {.type = TACVAL_ERR};
    }
    
    // Generate instructions for second instructions
    TacVal c_exp_2_val = emit_tac(instructions, c_exp_2);
    
    TacInstruction jump_if_not_zero_2 = {.type = TACINSTRUCTION_JUMPIFNOTZERO, .conditional_jump.condition = c_exp_2_val};
    strncpy(jump_if_not_zero_2.conditional_jump.identifier, true_label.label.identifier, TOKEN_IDENTIFIER_LENGTH);
    if (TacInstructionArray_append(instructions, jump_if_not_zero_2)) {
        fprintf(stderr, "Error: Could not add instruction to TAC instruction array for conditional jump\n");
        return (TacVal) {.type = TACVAL_ERR};
    }

    // Create result variable
    TacVal result = {.type = TACVAL_VAR};
    generate_temp_name(&result);

    TacInstruction copy_1 = {.type = TACINSTRUCTION_COPY, .copy.src = (TacVal) {.type = TACVAL_CONST, .val = 1}, .copy.dst = result};
    
    TacInstruction jump = {.type = TACINSTRUCTION_JUMP};
    strncpy(jump.unconditional_jump.identifier, end_label.label.identifier, TOKEN_IDENTIFIER_LENGTH);

    TacInstruction copy_0 = {.type = TACINSTRUCTION_COPY, .copy.src = (TacVal) {.type = TACVAL_CONST, .val = 0}, .copy.dst = result};

    if (TacInstructionArray_append(instructions, copy_0) ||
        TacInstructionArray_append(instructions, jump) ||
        TacInstructionArray_append(instructions, true_label) ||
        TacInstructionArray_append(instructions, copy_1) ||
        TacInstructionArray_append(instructions, end_label)) {
        fprintf(stderr, "Error: Could not add instruction to TAC instruction array\n");
        return (TacVal) {.type = TACVAL_ERR};
    }

    return result;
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
            // Since we have short-circuit evaluation for logical and, or
            if (c_exp->binop->type == BINOP_LOGAND) return emit_and(instructions, c_exp->binop->lhs, c_exp->binop->rhs);
            if (c_exp->binop->type == BINOP_LOGOR) return emit_or(instructions, c_exp->binop->lhs, c_exp->binop->rhs);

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
                    case(UNOP_LOGNOT): printf("LogNot("); break;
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
                    case(BINOP_LOGAND): printf("LogAnd("); break;
                    case(BINOP_LOGOR): printf("LogOr("); break;
                    case(BINOP_EQUAL): printf("Equal("); break;
                    case(BINOP_NOTEQUAL): printf("NotEqual("); break;
                    case(BINOP_LESSTHAN): printf("LessThan("); break;
                    case(BINOP_GREATERTHAN): printf("GreaterThan("); break;
                    case(BINOP_LESSTHANOREQUAL): printf("LessThanOrEqual("); break;
                    case(BINOP_GREATERTHANOREQUAL): printf("GreaterThanOrEqual("); break;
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

            case(TACINSTRUCTION_COPY):
                printf("Copy(");

                pretty_print_tac_val(instructions.arr[i].copy.src);
                printf(",");
                pretty_print_tac_val(instructions.arr[i].copy.dst);

                printf(");");

                break;
            
            case(TACINSTRUCTION_JUMP):
                printf("Jump('%s');", instructions.arr[i].unconditional_jump.identifier);
                break;

            case(TACINSTRUCTION_JUMPIFZERO):
                printf("JumpIfZero(");

                pretty_print_tac_val(instructions.arr[i].conditional_jump.condition);
                printf(",");
                printf("'%s'", instructions.arr[i].conditional_jump.identifier);

                printf(");");

                break;

            case(TACINSTRUCTION_JUMPIFNOTZERO):
                printf("JumpIfNotZero(");

                pretty_print_tac_val(instructions.arr[i].conditional_jump.condition);
                printf(",");
                printf("'%s'", instructions.arr[i].conditional_jump.identifier);

                printf(");");

                break;

            case(TACINSTRUCTION_LABEL):
                printf("Label('%s');", instructions.arr[i].label.identifier);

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