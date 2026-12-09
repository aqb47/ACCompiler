#include "../include/asm.h"
#include "../include/lexer.h"

#include <stdio.h>
#include <stdlib.h>

// Prototypes
static int InstructionArray_init(InstructionArray* instructions);
static int InstructionArray_append(InstructionArray* instructions, Instruction instruction);

static AsmFunction* get_asm_function(Function* c_function);
static int get_instructions(InstructionArray* instructions, Statement* c_statement);
static Operand get_operand(Expression* c_expression);

// Initialize dynamic instructions array
static int InstructionArray_init(InstructionArray* instructions) {
    instructions->arr = malloc(sizeof(Instruction));
    if (instructions->arr == NULL) {
        return 1;
    }

    instructions->size = 0;
    instructions->capacity = 1;

    return 0;
}

// Add an instruction to the array, resizing if necessary
static int InstructionArray_append(InstructionArray* instructions, Instruction instruction) {
    if (instructions->size >= instructions->capacity) {
        Instruction* temp = realloc(instructions->arr, sizeof(Instruction) * 2 * instructions->capacity);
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

AsmProgram* get_asm_ast(Program* c_ast) {
    // Allocate
    AsmProgram* asm_program = malloc(sizeof(AsmProgram));
    if (asm_program == NULL) {
        fprintf(stderr, "Error: Could not allocate memory for asm program\n");

        return NULL;
    }

    // Get function
    asm_program->function = get_asm_function(c_ast->function);
    if (asm_program->function == NULL) {
        free(asm_program);
        return NULL;
    }

    return asm_program;
}

static AsmFunction* get_asm_function(Function* c_function) {
    // Allocate 
    AsmFunction* asm_function = malloc(sizeof(AsmFunction));
    if (asm_function == NULL) {
        fprintf(stderr, "Error: Could not allocate memory for asm function\n");
        
        return NULL;
    }

    // Get name of function
    strncpy(asm_function->name, c_function->name, TOKEN_IDENTIFIER_LENGTH);

    // Get body
    if (get_instructions(&asm_function->instructions, c_function->body)) {
        free(asm_function);
        return NULL;
    }

    return asm_function;
}

static int get_instructions(InstructionArray* instructions, Statement* c_statement) {
    // Allocate
    if (InstructionArray_init(instructions)) {
        fprintf(stderr, "Error: Could not allocate memory for asm instruction list\n");
        
        return 1;
    }

    // Generate instruction based on statement type
    switch (c_statement->type) {
        case(STATEMENT_RETURN): {
            Operand src = get_operand(c_statement->ret.value);
            Operand dst = (Operand) {.type = OP_REG};

            if (InstructionArray_append(instructions, (Instruction) {.type = INSTRUCTION_MOV, .Mov.src = src, .Mov.dst = dst}) ||
                InstructionArray_append(instructions, (Instruction) {.type = INSTRUCTION_RET})) {
                fprintf(stderr, "Error: Could not add instruction to asm instruction list\n");

                free(instructions->arr);
                return 3;
            }
        }
    }

    return 0;
}

static Operand get_operand(Expression* c_expression) {
    Operand operand;

    // Generate operand based on expression type
    switch(c_expression->type) {
        case(EXP_CONST):
            operand.type = OP_IMM;
            operand.val = c_expression->constant;
    }

    return operand;
}

void free_asm_ast(AsmProgram* program) {
    free(program->function->instructions.arr);
    free(program->function);
    free(program);
}
