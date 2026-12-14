#include "../include/asm.h"
#include "../include/lexer.h"
#include "../include/tac.h"

#include <stdio.h>
#include <stdlib.h>

static int allocated_bytes = 0;

// Prototypes
static int AsmInstructionArray_init(AsmInstructionArray* instructions);
static int AsmInstructionArray_append(AsmInstructionArray* instructions, AsmInstruction instruction);
static int AsmInstructionArray_insert(AsmInstructionArray* instructions, AsmInstruction instruction, int idx);

static AsmFunction* get_asm_function(TacFunction* tac_function);
static int get_asm_instructions(AsmInstructionArray* instructions, TacInstructionArray* tac_instructions);
static AsmOperand get_asm_operand(TacVal tac_val);

static void replace_pseudoregisters(AsmInstructionArray* instructions);
static void put_concrete_adress(AsmOperand* operand);

static int fix_invalid_instructions(AsmInstructionArray* instructions);

static void pretty_print_asm_instructions(AsmInstructionArray instructions);
static void pretty_print_operand(AsmOperand operand);

// Initialize dynamic instructions array
static int AsmInstructionArray_init(AsmInstructionArray* instructions) {
    instructions->arr = malloc(sizeof(AsmInstruction));
    if (instructions->arr == NULL) {
        return 1;
    }

    instructions->size = 0;
    instructions->capacity = 1;

    return 0;
}

// Add an instruction to the array, resizing if necessary
static int AsmInstructionArray_append(AsmInstructionArray* instructions, AsmInstruction instruction) {
    if (instructions->size >= instructions->capacity) {
        AsmInstruction* temp = realloc(instructions->arr, sizeof(AsmInstruction) * 2 * instructions->capacity);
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

static int AsmInstructionArray_insert(AsmInstructionArray* instructions, AsmInstruction instruction, int idx) {
    if (instructions->size >= instructions->capacity) {
        AsmInstruction* temp = realloc(instructions->arr, sizeof(AsmInstruction) * 2 * instructions->capacity);
        if (temp == NULL) {
            return 1;         
        }

        instructions->capacity *= 2;

        instructions->arr = temp;
    }

    // Shift instructions to right
    for (int i = instructions->size - 1; i >= idx; i--) {
        instructions->arr[i + 1] = instructions->arr[i];
    }

    // Put in new instruction at idx
    instructions->arr[idx] = instruction;
    (instructions->size)++;

    return 0;
}

AsmProgram* get_asm_ast(TacProgram* tac_ast) {
    // Pass 1: Produce assembly AST, refer to temporary variables directly with pseudoregisters

    // Allocate
    AsmProgram* asm_program = malloc(sizeof(AsmProgram));
    if (asm_program == NULL) {
        fprintf(stderr, "Error: Could not allocate memory for asm program\n");

        return NULL;
    }

    // Get function
    asm_program->function = get_asm_function(tac_ast->function);
    if (asm_program->function == NULL) {
        free(asm_program);
        return NULL;
    }

    // Pass 2: Replace pseudoregisters with concrete adresses on the stack
    replace_pseudoregisters(&asm_program->function->instructions);

    // Pass 3: Fix invalid instructions where both operands are memory adresses
    if (fix_invalid_instructions(&asm_program->function->instructions)) {
        free_asm_ast(asm_program);
        return NULL;
    }

    // Update total allocated bytes for function prologue
    asm_program->function->instructions.arr[0].bytes = allocated_bytes;

    return asm_program;
}

static AsmFunction* get_asm_function(TacFunction* tac_function) {
    // Allocate 
    AsmFunction* asm_function = malloc(sizeof(AsmFunction));
    if (asm_function == NULL) {
        fprintf(stderr, "Error: Could not allocate memory for asm function\n");
        
        return NULL;
    }

    // Get name of function
    strncpy(asm_function->name, tac_function->name, TOKEN_IDENTIFIER_LENGTH);

    // Get body
    if (get_asm_instructions(&asm_function->instructions, &tac_function->instructions)) {
        free(asm_function);
        return NULL;
    }

    return asm_function;
}

static int get_asm_instructions(AsmInstructionArray* instructions, TacInstructionArray* tac_instructions) {
    // Allocate
    if (AsmInstructionArray_init(instructions)) {
        fprintf(stderr, "Error: Could not allocate memory for asm instruction list\n");
        
        return 1;
    }

    // The first instruction will be the stack allocation instruction for the function prologue, the exact bytes to be allocated will be filled in subsequent passes
    if (AsmInstructionArray_append(instructions, (AsmInstruction) {.type = INSTRUCTION_ALLOCATESTACK, .bytes = allocated_bytes})) {
        fprintf(stderr, "Error: Could not add stack allocation instruction to asm instruction list\n");

        free(instructions->arr);
        return 2;
    }

    // Generate instruction based on TAC instruction list
    for (int i = 0; i < tac_instructions->size; i++) {
        switch(tac_instructions->arr[i].type) {
            case(TACINSTRUCTION_RETURN): {
                AsmOperand val = get_asm_operand(tac_instructions->arr[i].val);
                AsmOperand dst = (AsmOperand) {.type = OP_REG, .reg_type = AX};

                if (AsmInstructionArray_append(instructions, (AsmInstruction) {.type = INSTRUCTION_MOV, .mov.src = val, .mov.dst = dst}) ||
                    AsmInstructionArray_append(instructions, (AsmInstruction) {.type = INSTRUCTION_RET})) {
                        fprintf(stderr, "Error: Could not add instruction to asm instruction list\n");
                        
                        free(instructions->arr);
                        return 3;
                }
                
                break;
            }

            case(TACINSTRUCTION_UNARY): {
                AsmOperand src = get_asm_operand(tac_instructions->arr[i].unop.src);
                AsmOperand dst = get_asm_operand(tac_instructions->arr[i].unop.dst);
                UnopType op = tac_instructions->arr[i].unop.op;

                if (AsmInstructionArray_append(instructions, (AsmInstruction) {.type = INSTRUCTION_MOV, .mov.src = src, .mov.dst = dst}) ||
                    AsmInstructionArray_append(instructions, (AsmInstruction) {.type = INSTRUCTION_UNARY, .unop.op = op, .unop.dst = dst})) {
                        fprintf(stderr, "Error: Could not add instruction to asm instruction list\n");
                        
                        free(instructions->arr);
                        return 4;
                    }

                break;
            }
        }
    }

    return 0;
}

static AsmOperand get_asm_operand(TacVal tac_val) {
    AsmOperand operand;

    // Generate operand based on TAC value
    switch(tac_val.type) {
        case(TACVAL_CONST):
            operand.type = OP_IMM;
            operand.val = tac_val.val;
            break;

        case(TACVAL_VAR):
            operand.type = OP_PSEUDO;
            strncpy(operand.identifier, tac_val.name, TOKEN_IDENTIFIER_LENGTH);
            break;

        case(TACVAL_ERR):
            operand.type = OP_ERR;
            break;
    }

    return operand;
}

static void replace_pseudoregisters(AsmInstructionArray* instructions) {
    for (int i = 0; i < instructions->size; i++) {
        switch(instructions->arr[i].type) {
            case(INSTRUCTION_MOV):
                if (instructions->arr[i].mov.src.type == OP_PSEUDO) {
                    put_concrete_adress(&instructions->arr[i].mov.src);
                }

                if (instructions->arr[i].mov.dst.type == OP_PSEUDO) {
                    put_concrete_adress(&instructions->arr[i].mov.dst);
                }

                break;

            case(INSTRUCTION_UNARY):
                if (instructions->arr[i].unop.dst.type == OP_PSEUDO) {
                    put_concrete_adress(&instructions->arr[i].unop.dst);
                }

                break;

            default: break;
        }
    }
}

static int fix_invalid_instructions(AsmInstructionArray* instructions) {
    for (int i = 0; i < instructions->size; i++) {
        if (instructions->arr[i].type == INSTRUCTION_MOV) {
            if (instructions->arr[i].mov.src.type == OP_STACK && instructions->arr[i].mov.dst.type == OP_STACK) {
                // Mov(src, dst) -> Mov(src, Reg(R10)), Mov(Reg(R10), dst)
                AsmOperand dst = instructions->arr[i].mov.dst;
                AsmOperand reg = (AsmOperand) {.type = OP_REG, .reg_type = R10};

                instructions->arr[i].mov.dst = reg;

                if (AsmInstructionArray_insert(instructions, (AsmInstruction) {.type = INSTRUCTION_MOV, .mov.src = reg, .mov.dst = dst}, i + 1)) {
                    fprintf(stderr, "Error: Could not insert instruction in asm instruction list\n");

                    return 1;
                }
            }
        }
    }

    return 0;
}

static void pretty_print_operand(AsmOperand operand) {
    switch(operand.type) {
        case(OP_IMM):
            printf("%d", operand.val);
            break;
        
        case(OP_ERR):
            printf("ERR");
            break;
        
        case(OP_PSEUDO):
            printf("%s", operand.identifier);
            break;
        
        case(OP_REG):
            switch(operand.reg_type) {
                case(R10): printf("R10"); break;
                case(AX): printf("AX"); break;
            }
            break;

        case(OP_STACK):
            printf("Stack(%d)", operand.stack_adress);
            break;
    }
}

static void pretty_print_asm_instructions(AsmInstructionArray instructions) {
    for (int i = 0; i < instructions.size; i++) {
        switch(instructions.arr[i].type) {
            case(INSTRUCTION_ALLOCATESTACK):
                printf("Allocate(%d); ", instructions.arr[i].bytes); break;
            
            case(INSTRUCTION_MOV):
                printf("Mov(");
                pretty_print_operand(instructions.arr[i].mov.src);
                printf(",");
                pretty_print_operand(instructions.arr[i].mov.dst);
                printf("); ");

                break;

            case(INSTRUCTION_RET):
                printf("Ret");
                break;
            
            case(INSTRUCTION_UNARY):
                switch(instructions.arr[i].unop.op) {
                    case(UNOP_NEGATE): printf("Neg("); break;
                    case(UNOP_COMPLEMENT): printf("Not("); break;
                }

                pretty_print_operand(instructions.arr[i].unop.dst);
                printf("); ");
                break;
        }
    }
}

void pretty_print_asm(AsmProgram* program) {
    printf("Program(\n");
    printf("\tFunction(\n");
    printf("\t\tname='%s'\n", program->function->name);
    printf("\t\tbody=("); pretty_print_asm_instructions(program->function->instructions); printf(")\n");
    printf("\t)\n");
    printf(")\n");
}

static void put_concrete_adress(AsmOperand* operand) {
    int count;
    sscanf(operand->identifier, "tmp.%d", &count);
    count++;

    if (count * 4 > allocated_bytes) allocated_bytes = 4 * count;

    operand->type = OP_STACK;
    operand->stack_adress = -4 * count;
}

void free_asm_ast(AsmProgram* program) {
    free(program->function->instructions.arr);
    free(program->function);
    free(program);
}
