#include "../include/asm.h"
#include "../include/lexer.h"
#include "../include/tac.h"
#include "../include/da.h"

#include <stdio.h>
#include <stdlib.h>

static int allocated_bytes = 0;

static AsmFunction* get_asm_function(TacFunction* tac_function);
static int get_asm_instructions(AsmInstructionArray* instructions, TacInstructionArray* tac_instructions);
static AsmOperand get_asm_operand(TacVal tac_val);

static void replace_pseudoregisters(AsmInstructionArray* instructions);
static void put_concrete_adress(AsmOperand* operand);

static int fix_invalid_instructions(AsmInstructionArray* instructions);

static void pretty_print_asm_instructions(AsmInstructionArray instructions);
static void pretty_print_operand(AsmOperand operand);
static void pretty_print_cc(ConditionCode cc);

static ConditionCode get_cc(BinopType type);
static int is_conditional(BinopType type);

static ConditionCode get_cc(BinopType type) {
    if (type == BINOP_EQUAL) return E;
    if (type == BINOP_NOTEQUAL) return NE;
    if (type == BINOP_LESSTHAN) return L;
    if (type == BINOP_LESSTHANOREQUAL) return LE;
    if (type == BINOP_GREATERTHAN) return G;
    if (type == BINOP_GREATERTHANOREQUAL) return GE;

    return -1;
}

static int is_conditional(BinopType type) {
    return ((int) get_cc(type)) != -1;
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

                if (op == UNOP_LOGNOT) {
                    if (AsmInstructionArray_append(instructions, (AsmInstruction) {.type = INSTRUCTION_CMP, .cmp.src = (AsmOperand) {.type = OP_IMM, .val = 0}, .cmp.dst = src}) ||
                        AsmInstructionArray_append(instructions, (AsmInstruction) {.type = INSTRUCTION_MOV, .mov.src = (AsmOperand) {.type = OP_IMM, .val = 0}, .mov.dst = dst}) ||
                        AsmInstructionArray_append(instructions, (AsmInstruction) {.type = INSTRUCTION_SETCC, .set_cc.cc = E, .set_cc.operand = dst})) {
                        fprintf(stderr, "Error: Could not add conditional binary unary instruction to asm instruction list\n");
                    
                        free(instructions->arr);
                        return 4;
                    }
                }
                else {
                    if (AsmInstructionArray_append(instructions, (AsmInstruction) {.type = INSTRUCTION_MOV, .mov.src = src, .mov.dst = dst}) ||
                        AsmInstructionArray_append(instructions, (AsmInstruction) {.type = INSTRUCTION_UNARY, .unop.op = op, .unop.dst = dst})) {
                        fprintf(stderr, "Error: Could not add unary operation instruction to asm instruction list\n");
                        
                        free(instructions->arr);
                        return 5;
                    }
                }

                break;
            }

            case(TACINSTRUCTION_BINARY): {
                AsmOperand src1 = get_asm_operand(tac_instructions->arr[i].binop.src1);
                AsmOperand src2 = get_asm_operand(tac_instructions->arr[i].binop.src2);
                AsmOperand dst = get_asm_operand(tac_instructions->arr[i].binop.dst);
                
                BinopType op = tac_instructions->arr[i].binop.op;

                // For conditionals
                if (is_conditional(op)) {
                    if (AsmInstructionArray_append(instructions, (AsmInstruction) {.type = INSTRUCTION_CMP, .cmp.src = src2, .cmp.dst = src1}) ||
                        AsmInstructionArray_append(instructions, (AsmInstruction) {.type = INSTRUCTION_MOV, .mov.src = (AsmOperand) {.type = OP_IMM, .val = 0}, .mov.dst = dst}) ||
                        AsmInstructionArray_append(instructions, (AsmInstruction) {.type = INSTRUCTION_SETCC, .set_cc.cc = get_cc(op), .set_cc.operand = dst})) {
                        fprintf(stderr, "Error: Could not add conditional binary operation instruction to asm instruction list\n");
                    
                        free(instructions->arr);
                        return 6;
                    }
                }
                // For add, sub, mul and bitwise operators
                else if (op != BINOP_DIV && op != BINOP_MOD) {
                    if (AsmInstructionArray_append(instructions, (AsmInstruction) {.type = INSTRUCTION_MOV, .mov.src = src1, .mov.dst = dst}) ||
                        AsmInstructionArray_append(instructions, (AsmInstruction) {.type = INSTRUCTION_BINARY, .binop.op = op, .binop.src = src2, .binop.dst = dst})) {
                        fprintf(stderr, "Error: Could not add binary operation instruction to asm instruction list\n");
                    
                        free(instructions->arr);
                        return 7;
                    }
                }

                // For div, mod
                else {
                    AsmOperand src_reg = {.type = OP_REG};

                    if (op == BINOP_DIV) {
                        src_reg.reg_type = AX;
                    }
                    else if (op == BINOP_MOD) {
                        src_reg.reg_type = DX;
                    }

                    if (AsmInstructionArray_append(instructions, (AsmInstruction) {.type = INSTRUCTION_MOV, .mov.src = src1, .mov.dst = (AsmOperand) {.type = OP_REG, .reg_type = AX}}) ||
                        AsmInstructionArray_append(instructions, (AsmInstruction) {.type = INSTRUCTION_CDQ}) ||
                        AsmInstructionArray_append(instructions, (AsmInstruction) {.type = INSTRUCTION_IDIV, .divisor = src2}) ||
                        AsmInstructionArray_append(instructions, (AsmInstruction) {.type = INSTRUCTION_MOV, .mov.src = src_reg, .mov.dst = dst})) {
                        fprintf(stderr, "Error: Could not add division instruction to asm instruction list\n");
                    
                        free(instructions->arr);
                        return 8;
                    }
                }

                break;
            }

            case(TACINSTRUCTION_JUMP): {
                AsmInstruction jmp_instr = {.type = INSTRUCTION_JMP};
                strncpy(jmp_instr.jmp.identifier, tac_instructions->arr[i].unconditional_jump.identifier, TOKEN_IDENTIFIER_LENGTH);

                if (AsmInstructionArray_append(instructions, jmp_instr)) {
                    fprintf(stderr, "Error: Could not add unconditional jump instruction to asm instruction list\n");

                    free(instructions->arr);
                    return 9;
                }

                break;
            }

            case(TACINSTRUCTION_JUMPIFZERO): // Fall through
            case(TACINSTRUCTION_JUMPIFNOTZERO): {
                ConditionCode cc = tac_instructions->arr[i].type == TACINSTRUCTION_JUMPIFZERO? E : NE;

                AsmInstruction cmp_instr = {.type = INSTRUCTION_CMP, .cmp.src = (AsmOperand) {.type = OP_IMM, .val = 0}, .cmp.dst = get_asm_operand(tac_instructions->arr[i].conditional_jump.condition)};
                AsmInstruction jmp_instr = {.type = INSTRUCTION_JMPCC, .jmp_cc.cc = cc};
                strncpy(jmp_instr.jmp_cc.identifier, tac_instructions->arr[i].conditional_jump.identifier, TOKEN_IDENTIFIER_LENGTH);

                if (AsmInstructionArray_append(instructions, cmp_instr) ||
                    AsmInstructionArray_append(instructions, jmp_instr)) {
                    fprintf(stderr, "Error: Could not add conditional jump instruction to asm instruction list\n");

                    free(instructions->arr);
                    return 10;
                }

                break;
            }

            case(TACINSTRUCTION_LABEL): {
                AsmInstruction label_instr = {.type = INSTRUCTION_LABEL};
                strncpy(label_instr.label.identifier, tac_instructions->arr[i].label.identifier, TOKEN_IDENTIFIER_LENGTH);

                if (AsmInstructionArray_append(instructions, label_instr)) {
                    fprintf(stderr, "Error: Could not add label to asm instruction list\n");

                    free(instructions->arr);
                    return 11;
                }

                break;
            }

            case(TACINSTRUCTION_COPY): {
                AsmInstruction mov_insr = {.type = INSTRUCTION_MOV};
                mov_insr.mov.src = get_asm_operand(tac_instructions->arr[i].copy.src);
                mov_insr.mov.dst = get_asm_operand(tac_instructions->arr[i].copy.dst);

                if (AsmInstructionArray_append(instructions, mov_insr)) {
                    fprintf(stderr, "Error: Could not add mov instruction to asm instruction list\n");

                    free(instructions->arr);
                    return 12;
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
            
            case(INSTRUCTION_BINARY):
                if (instructions->arr[i].binop.src.type == OP_PSEUDO) {
                    put_concrete_adress(&instructions->arr[i].binop.src);
                }

                if (instructions->arr[i].binop.dst.type == OP_PSEUDO) {
                    put_concrete_adress(&instructions->arr[i].binop.dst);
                }

                break;

            case(INSTRUCTION_IDIV):
                if (instructions->arr[i].divisor.type == OP_PSEUDO) {
                    put_concrete_adress(&instructions->arr[i].divisor);
                }

                break;
            
            case(INSTRUCTION_CMP):
                if (instructions->arr[i].cmp.src.type == OP_PSEUDO) {
                    put_concrete_adress(&instructions->arr[i].cmp.src);
                }

                if (instructions->arr[i].cmp.dst.type == OP_PSEUDO) {
                    put_concrete_adress(&instructions->arr[i].cmp.dst);
                }

                break;

            case(INSTRUCTION_SETCC):
                if (instructions->arr[i].set_cc.operand.type == OP_PSEUDO) {
                    put_concrete_adress(&instructions->arr[i].set_cc.operand);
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

        if (instructions->arr[i].type == INSTRUCTION_BINARY) {
            BinopType op = instructions->arr[i].binop.op;
            AsmOperand src = instructions->arr[i].binop.src;
            AsmOperand dst = instructions->arr[i].binop.dst;

            if ((op == BINOP_ADD || op == BINOP_SUB || op == BINOP_OR || op == BINOP_AND || op == BINOP_XOR) && (src.type == OP_STACK && dst.type == OP_STACK)) {
                // Binop(src, dst) -> Mov(src, Reg(R10)), Binop(Reg(R10), dst)
                AsmOperand reg = (AsmOperand) {.type = OP_REG, .reg_type = R10};

                instructions->arr[i].binop.src = reg;

                if (AsmInstructionArray_insert(instructions, (AsmInstruction) {.type = INSTRUCTION_MOV, .mov.src = src, .mov.dst = reg}, i)) {
                    fprintf(stderr, "Error: Could not insert instruction in asm instruction list\n");

                    return 2;
                }
            }
            
            else if ((op == BINOP_LSHIFT || op == BINOP_RSHIFT) && src.type != OP_IMM  && (src.type != OP_REG && src.reg_type != CX)) {
                // LShift/Rshift(src, dst) -> Mov(src, Reg(CX)), LShift/Rshift(Reg(CX), dst)
                AsmOperand reg = (AsmOperand) {.type = OP_REG, .reg_type = CX};

                instructions->arr[i].binop.src = reg;

                if (AsmInstructionArray_insert(instructions, (AsmInstruction) {.type = INSTRUCTION_MOV, .mov.src = src, .mov.dst = reg}, i)) {
                    fprintf(stderr, "Error: Could not insert instruction in asm instruction list\n");

                    return 3;
                }
            }
            
            else if (op == BINOP_MUL && dst.type == OP_STACK) {
                // Imul(src, dst) -> Mov(dst, R11), Imul(src, R11), Mov(R11, dst)
                AsmOperand reg = (AsmOperand) {.type = OP_REG, .reg_type = R11};

                instructions->arr[i].binop.dst = reg;

                if (AsmInstructionArray_insert(instructions, (AsmInstruction) {.type = INSTRUCTION_MOV, .mov.src = dst, .mov.dst = reg}, i) ||
                    AsmInstructionArray_insert(instructions, (AsmInstruction) {.type = INSTRUCTION_MOV, .mov.src = reg, .mov.dst = dst}, i + 2)) {
                    fprintf(stderr, "Error: Could not insert instruction in asm instruction list\n");

                    return 4;
                }
            }
        }

        if (instructions->arr[i].type == INSTRUCTION_CMP) {
            AsmOperand src = instructions->arr[i].cmp.src;
            AsmOperand dst = instructions->arr[i].cmp.dst;
            AsmOperand reg = {.type = OP_REG};

            if (src.type == OP_STACK && dst.type == OP_STACK) {
                // Cmp(src, dst) -> Mov(src, Reg(R10)), Cmp(Reg(R10), dst)
                reg.reg_type = R10;

                instructions->arr[i].cmp.src = reg;

                if (AsmInstructionArray_insert(instructions, (AsmInstruction) {.type = INSTRUCTION_MOV, .mov.src = src, .mov.dst = reg}, i)) {
                    fprintf(stderr, "Error: Could not insert instruction in asm instruction list\n");

                    return 5;
                }
            }
            else if (dst.type == OP_IMM) {
                // Cmp(src, dst) -> Mov(dst, Reg(R11)), Cmp(src, Reg(R11))
                reg.reg_type = R11;

                instructions->arr[i].cmp.dst = reg;

                if (AsmInstructionArray_insert(instructions, (AsmInstruction) {.type = INSTRUCTION_MOV, .mov.src = dst, .mov.dst = reg}, i)) {
                    fprintf(stderr, "Error: Could not insert instruction in asm instruction list\n");

                    return 6;
                }
            }
        }

        if (instructions->arr[i].type == INSTRUCTION_IDIV) {
            if (instructions->arr[i].divisor.type == OP_IMM) {
                // Idiv(div) -> Mov(div, R10), Idiv(R10)
                AsmOperand reg = (AsmOperand) {.type = OP_REG, .reg_type = R10};
                AsmOperand div = instructions->arr[i].divisor;

                instructions->arr[i].divisor = reg;

                if (AsmInstructionArray_insert(instructions, (AsmInstruction) {.type = INSTRUCTION_MOV, .mov.src = div, .mov.dst = reg}, i)) {
                    fprintf(stderr, "Error: Could not insert instruction in asm instruction list\n");

                    return 7;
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
                case(R11): printf("R11"); break;
                case(R10): printf("R10"); break;
                case(CX): printf("CX"); break;
                case(AX): printf("AX"); break;
                case(DX): printf("DX"); break;
            }
            break;

        case(OP_STACK):
            printf("Stack(%d)", operand.stack_adress);
            break;
    }
}

static void pretty_print_cc(ConditionCode cc) {
    switch(cc) {
        case(E): printf("E"); break;
        case(NE): printf("NE"); break;
        case(L): printf("L"); break;
        case(LE): printf("LE"); break;
        case(G): printf("G"); break;
        case(GE): printf("GE"); break;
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
                printf("Ret;");
                break;
            
            case(INSTRUCTION_UNARY):
                switch(instructions.arr[i].unop.op) {
                    case(UNOP_NEGATE): printf("Neg("); break;
                    case(UNOP_COMPLEMENT): printf("Not("); break;

                    default: break;
                }

                pretty_print_operand(instructions.arr[i].unop.dst);
                printf("); ");
                break;

            case(INSTRUCTION_BINARY):
                switch(instructions.arr[i].binop.op) {
                    case(BINOP_ADD): printf("Addl("); break;
                    case(BINOP_SUB): printf("Subl("); break;
                    case(BINOP_MUL): printf("Imul("); break;

                    case(BINOP_AND): printf("Andl("); break;
                    case(BINOP_OR): printf("Orl("); break;
                    case(BINOP_XOR): printf("Xorl("); break;

                    case(BINOP_LSHIFT): printf("Sal("); break;
                    case(BINOP_RSHIFT): printf("Sar("); break;

                    default: break;
                }

                pretty_print_operand(instructions.arr[i].binop.src);
                printf(",");
                pretty_print_operand(instructions.arr[i].binop.dst);
                printf("); ");

                break;

            case(INSTRUCTION_CDQ):
                printf("CDQ; ");
                break;
            
            case(INSTRUCTION_IDIV):
                printf("Idiv(");

                pretty_print_operand(instructions.arr[i].divisor);
                printf("); ");

                break;

            case(INSTRUCTION_CMP):
                printf("Cmp(");

                pretty_print_operand(instructions.arr[i].cmp.src);
                printf(",");
                pretty_print_operand(instructions.arr[i].cmp.dst);
                printf(");");

                break;

            case(INSTRUCTION_JMP):
                printf("Jmp('%s');", instructions.arr[i].jmp.identifier);
                break;

            case(INSTRUCTION_JMPCC):
                printf("JmpCC(");

                pretty_print_cc(instructions.arr[i].jmp_cc.cc);
                printf(",'%s');", instructions.arr[i].jmp_cc.identifier);
                
                break;
            
            case(INSTRUCTION_LABEL):
                printf("Label('%s')", instructions.arr[i].label.identifier);
                break;
            
            case(INSTRUCTION_SETCC):
                printf("SetCC(");

                pretty_print_cc(instructions.arr[i].set_cc.cc);
                printf(",");
                pretty_print_operand(instructions.arr[i].set_cc.operand);

                printf(");");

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

// TODO: When we get to user-declared variables we should search variable-offset pairs for each identifier as the tmp.N format won't work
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
