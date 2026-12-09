#include "../include/parser.h"
#include "../include/lexer.h"

#include <stdio.h>
#include <stdlib.h>

static const char* tok_name(TokType type);

static TokType peek_token_type(TokArray* tokens);
static Token consume_token(TokArray* tokens);
static int expect_token(TokArray* tokens, TokType want, Token* into);

static Function* parse_function(TokArray* tokens);
static Statement* parse_statement(TokArray* tokens);
static Expression* parse_expression(TokArray* tokens);

static AsmFunction* get_asm_function(Function* c_function);
static int get_instructions(InstructionArray* instructions, Statement* c_statement);
static Operand get_operand(Expression* c_expression);

static void emit_function(AsmFunction* function, FILE* file);
static void emit_instruction(Instruction instruction, FILE* file);
static void emit_operand(Operand operand, FILE* file);

// Initialize dynamic instructions array
int InstructionArray_init(InstructionArray* instructions) {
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

// Get string for token type
const char* tok_name(TokType type) {
    switch (type) {
        case(TOK_CONST): return "constant";
        case(TOK_EOF): return "EOF";
        case(TOK_ERR): return "error";
        case(TOK_IDENT): return "identifier";
        case(TOK_INT): return "int";
        case(TOK_LBRACE): return "'{'";
        case(TOK_LPAREN): return "'('";
        case(TOK_RBRACE): return "'}'";
        case(TOK_RPAREN): return "')'";
        case(TOK_RETURN): return "return";
        case(TOK_SEMI): return "';'";
        case(TOK_VOID): return "void";
    }

    return "unknown";
}

int expect_token(TokArray* tokens, TokType want, Token* into) {
    Token token = consume_token(tokens);

    if (token.type != want) {
        if (token.type == TOK_EOF) fprintf(stderr, "Error: Expected token of type %s but reached end of file\n", tok_name(want));
        else fprintf(stderr, "Error: Expected token of type %s but got %s\nRow: %d, Col: %d\n", tok_name(want), tok_name(token.type), token.row, token.col);
        return 0;
    }

    if (into != NULL) *into = token;
    return 1;
}

// Get token type at current position of token list without advancing
TokType peek_token_type(TokArray* tokens) {
    return tokens->arr[tokens->pos].type;
}

// Return token at current position of token list while advancing position. If we run out of tokens return TOK_EOF
Token consume_token(TokArray* tokens) {
    Token token;

    if (tokens->pos < tokens->size) {
        token = tokens->arr[tokens->pos];
        tokens->pos += 1;
    }
    else token = (Token) {.type = TOK_EOF};

    return token;
}

Program* get_ast(TokArray* tokens) {
    // Allocate
    Program* program = malloc(sizeof(Program));
    if (program == NULL) {
        fprintf(stderr, "Error: Could not allocate memory for program\n");

        return NULL;
    }

    // Expect function
    Function* function = parse_function(tokens);
    if (function == NULL) {
        free(program);
        return NULL;
    }

    program->function = function;

    // Expect EOF
    if (!expect_token(tokens, TOK_EOF, NULL)) {
        free_ast(program);
        return NULL;
    }

    return program;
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
    }

    return asm_program;
}

Function* parse_function(TokArray* tokens) {
    // Allocate
    Function* function = malloc(sizeof(Function));
    if (function == NULL) {
        fprintf(stderr, "Error: Could not allocate memory for function\n");

        return NULL;
    }

    // Expect 'int', identifier, '(', void, ')', '{'
    Token name_token;
    if (!expect_token(tokens, TOK_INT, NULL) ||
        !expect_token(tokens, TOK_IDENT, &name_token) ||
        !expect_token(tokens, TOK_LPAREN, NULL) ||
        !expect_token(tokens, TOK_VOID, NULL) ||
        !expect_token(tokens, TOK_RPAREN, NULL) ||
        !expect_token(tokens, TOK_LBRACE, NULL)) {
            free(function);
            return NULL;
    }

    strncpy(function->name, name_token.identifier, TOKEN_IDENTIFIER_LENGTH);
    
    // Expect a statement
    Statement* statement = parse_statement(tokens);
    if (statement == NULL) {
        free(function);
        return NULL;
    }

    // Expect '}'
    if (!expect_token(tokens, TOK_RBRACE, NULL)) {
        free(statement->ret.value);
        free(statement);
        free(function);
        return NULL;
    }

    function->body = statement;
    return function;
}

AsmFunction* get_asm_function(Function* c_function) {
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

Statement* parse_statement(TokArray* tokens) {
    // Allocate
    Statement* statement = malloc(sizeof(Statement));
    if (statement == NULL) {
        fprintf(stderr, "Error: Could not allocate memory for statement\n");
        
        return NULL;
    }

    // Expect 'return'
    if (!expect_token(tokens, TOK_RETURN, NULL)) {
        free(statement);
        return NULL;
    }

    // Expect an expression
    Expression* exp = parse_expression(tokens);
    if (exp == NULL) {
        free(statement);
        return NULL;
    }

    // Expect ';'
    if (!expect_token(tokens, TOK_SEMI, NULL)) {
        free(exp);
        free(statement);
        return NULL;
    }

    statement->type = STATEMENT_RETURN;
    statement->ret.value = exp;
    return statement;
}

int get_instructions(InstructionArray* instructions, Statement* c_statement) {
    // Allocate
    if (InstructionArray_init(instructions)) {
        fprintf(stderr, "Error: Could not allocate memory for asm instruction list\n");
        
        return 1;
    }

    // Generate instruction based on statement type
    switch (c_statement->type) {
        case(STATEMENT_RETURN):
            Operand src = get_operand(c_statement->ret.value);
            Operand dst = (Operand) {.type = OP_REG};

            if (InstructionArray_append(instructions, (Instruction) {.type = INSTRUCTION_MOV, .Mov.src = src, .Mov.dst = dst}) ||
                InstructionArray_append(instructions, (Instruction) {.type = INSTRUCTION_RET})) {
                fprintf(stderr, "Error: Could not add instruction to asm instruction list\n");

                free(instructions->arr);
                return 3;
            }
    }

    return 0;
}

Expression* parse_expression(TokArray* tokens) {
    // Allocate
    Expression* exp = malloc(sizeof(Expression));
    if (exp == NULL) {
        fprintf(stderr, "Error: Could not allocate memory for expression\n");
        return NULL;
    }
    
    // Expect a constant
    Token constant_token;
    if (!expect_token(tokens, TOK_CONST, &constant_token)) {
        free(exp);
        return NULL;
    }

    exp->type = EXP_CONST;
    exp->constant = constant_token.value;
    return exp;
}

Operand get_operand(Expression* c_expression) {
    Operand operand;

    // Generate operand based on expression type
    switch(c_expression->type) {
        case(EXP_CONST):
            operand.type = OP_IMM;
            operand.val = c_expression->constant;
    }

    return operand;
}

void free_ast(Program* program) {
    free(program->function->body->ret.value);
    free(program->function->body);
    free(program->function);
    free(program);
}

void free_asm_ast(AsmProgram* program) {
    free(program->function->instructions.arr);
    free(program->function);
    free(program);
}

void pretty_print(Program* program) {
    printf("Program(\n");
    printf("    Function(\n");
    printf("        name='%s'\n", program->function->name);
    printf("        body=Return(\n");
    printf("            Constant(%d)\n", program->function->body->ret.value->constant);
    printf("        )\n");
    printf("    )\n");
    printf(")\n");
}

void emit_assembly(AsmProgram* program, const char* path) {
    // Open file
    FILE* file = fopen(path, "w");
    if (file == NULL) {
        fprintf(stderr, "Error: Could not open '.s' file\n");
    }

    // Emit function definition
    emit_function(program->function, file);

    // This is to prevent an executable stack (on linux)
    fprintf(file, "\n.section .note.GNU-stack,\"\", @progbits\n");

    // Close file
    fclose(file);

    return;
}

void emit_function(AsmFunction* function, FILE* file) {
    fprintf(file, "\t.globl %s\n", function->name);
    fprintf(file, "%s:\n", function->name);
    
    for (int i = 0; i < function->instructions.size; i++) {
        fprintf(file, "\t");
        emit_instruction(function->instructions.arr[i], file);
        fprintf(file, "\n");
    }
}

void emit_instruction(Instruction instruction, FILE* file) {
    switch(instruction.type) {
        case(INSTRUCTION_MOV):
            fprintf(file, "movl "); emit_operand(instruction.Mov.src, file); fprintf(file, ", "); emit_operand(instruction.Mov.dst, file);
            break;

        case(INSTRUCTION_RET):
            fprintf(file, "ret");
            break;
    }
}

void emit_operand(Operand operand, FILE* file) {
    switch(operand.type) {
        case(OP_IMM):
            fprintf(file, "$%d", operand.val);
            break;

        case(OP_REG):
            fprintf(file, "%%eax");
            break;
    }
}