#include "../include/emit.h"
#include "../include/asm.h"

#include <stdio.h>

static void emit_function(AsmFunction* function, FILE* file);
static void emit_instruction(AsmInstruction instruction, FILE* file);
static void emit_operand(AsmOperand operand, FILE* file, int bits);

int emit_assembly(AsmProgram* program, const char* path) {
    // Open file
    FILE* file = fopen(path, "w");
    if (file == NULL) {
        fprintf(stderr, "Error: Could not open '.s' file\n");
        return 1;
    }

    // Emit function definition
    emit_function(program->function, file);

    // This is to prevent an executable stack (on linux)
    fprintf(file, "\n.section .note.GNU-stack,\"\",@progbits\n");

    // Close file
    fclose(file);

    return 0;
}

static void emit_function(AsmFunction* function, FILE* file) {
    fprintf(file, "\t.globl %s\n", function->name);
    fprintf(file, "%s:\n", function->name);
    
    for (int i = 0; i < function->instructions.size; i++) {
        fprintf(file, "\t");
        emit_instruction(function->instructions.arr[i], file);
        fprintf(file, "\n");
    }
}

static void emit_instruction(AsmInstruction instruction, FILE* file) {
    switch(instruction.type) {
        case(INSTRUCTION_ALLOCATESTACK):
            fprintf(file, "pushq %%rbp\n\tmovq %%rsp, %%rbp\n\tsubq $%d, %%rsp", instruction.bytes); // Function prologue
            break;

        case(INSTRUCTION_MOV):
            fprintf(file, "movl "); emit_operand(instruction.mov.src, file, 32); fprintf(file, ", "); emit_operand(instruction.mov.dst, file, 32);
            break;

        case(INSTRUCTION_UNARY):
            switch(instruction.unop.op) {
                case(UNOP_NEGATE): fprintf(file, "negl "); break;
                case(UNOP_COMPLEMENT): fprintf(file, "notl "); break;
            }

            emit_operand(instruction.unop.dst, file, 32);

            break;

        case(INSTRUCTION_BINARY):
            switch(instruction.binop.op) {
                case(BINOP_ADD): fprintf(file, "addl "); break;
                case(BINOP_SUB): fprintf(file, "subl "); break;
                case(BINOP_MUL): fprintf(file, "imull "); break;
                case(BINOP_AND): fprintf(file, "andl "); break;
                case(BINOP_OR): fprintf(file, "orl "); break;
                case(BINOP_XOR): fprintf(file, "xorl "); break;
                case(BINOP_LSHIFT): fprintf(file, "sall "); break;
                case(BINOP_RSHIFT): fprintf(file, "sarl "); break;

                default: break;
            }

            // Using CX as the source operand for a shift instruction means it's used as a count, so we use 8 bit version
            if ((instruction.binop.op == BINOP_LSHIFT || instruction.binop.op == BINOP_RSHIFT) && (instruction.binop.src.type == OP_REG && instruction.binop.src.reg_type == CX)) {
                emit_operand(instruction.binop.src, file, 8); fprintf(file, ", "); emit_operand(instruction.binop.dst, file, 32);    
            }
            else { 
                emit_operand(instruction.binop.src, file, 32); fprintf(file, ", "); emit_operand(instruction.binop.dst, file, 32);
            }

            break;

        case(INSTRUCTION_IDIV):
            fprintf(file, "idivl "); emit_operand(instruction.divisor, file, 32);
            break;

        case(INSTRUCTION_CDQ):
            fprintf(file, "cdq");
            break;

        case(INSTRUCTION_RET):
            fprintf(file, "movq %%rbp, %%rsp\n\tpopq %%rbp\n\tret"); // Function epilogue
            break;
    }
}

static void emit_operand(AsmOperand operand, FILE* file, int bits) {
    switch(operand.type) {
        case(OP_IMM):
            fprintf(file, "$%d", operand.val);
            break;

        case(OP_REG):
            switch(operand.reg_type) {
                case(R10): fprintf(file, "%%r10d"); break;
                case(R11): fprintf(file, "%%r11d"); break;
                case(DX): fprintf(file, "%%edx"); break;
                case(AX): fprintf(file, "%%eax"); break;

                case(CX): 
                    if (bits == 8) fprintf(file, "%%cl");
                    if (bits == 32) fprintf(file, "%%ecx");

                    break;
            }
            break;
        
        case(OP_STACK):
            fprintf(file, "%d(%%rbp)", operand.stack_adress);
            break;

        default: fprintf(file, "ERR");
    }
}