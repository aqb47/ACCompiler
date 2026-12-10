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

// Get string for token type
static const char* tok_name(TokType type) {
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
        case(TOK_HYPHEN): return "-";
        case(TOK_TILDE): return "~";
        case(TOK_DECREMENT): return "--";
    }

    return "unknown";
}

static int expect_token(TokArray* tokens, TokType want, Token* into) {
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
static TokType peek_token_type(TokArray* tokens) {
    return tokens->arr[tokens->pos].type;
}

// Return token at current position of token list while advancing position. If we run out of tokens return TOK_EOF
static Token consume_token(TokArray* tokens) {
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

static Function* parse_function(TokArray* tokens) {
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

static Statement* parse_statement(TokArray* tokens) {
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

static Expression* parse_expression(TokArray* tokens) {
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

void free_ast(Program* program) {
    free(program->function->body->ret.value);
    free(program->function->body);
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