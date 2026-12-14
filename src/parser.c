#include "../include/parser.h"
#include "../include/lexer.h"

#include <stdio.h>
#include <stdlib.h>

static const char* tok_name(TokType type);

static TokType peek_token_type(Lexer* lexer);
static Token consume_token(Lexer* lexer);
static int expect_token(Lexer* lexer, TokType want, Token* into);

static Function* parse_function(Lexer* lexer);
static Statement* parse_statement(Lexer* lexer);
static Expression* parse_expression(Lexer* lexer);
static Unop* parse_unop(Lexer* lexer);

static void free_expression(Expression* exp);

static void pretty_print_expression(Expression* exp);
static void pretty_print_unop(Unop* unop);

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

static int expect_token(Lexer* lexer, TokType want, Token* into) {
    Token token = consume_token(lexer);

    if (token.type != want) {
        if (token.type == TOK_EOF) fprintf(stderr, "Error: Expected token of type %s but reached end of file\n", tok_name(want));
        else fprintf(stderr, "Error: Expected token of type %s but got %s\nRow: %d, Col: %d\n", tok_name(want), tok_name(token.type), token.row, token.col);
        return 0;
    }

    if (into != NULL) *into = token;
    return 1;
}

// Get token type at current position of token list without advancing
static TokType peek_token_type(Lexer* lexer) {
    if (lexer->pos >= lexer->tokens.size) return TOK_ERR;

    return lexer->tokens.arr[lexer->pos].type;
}

// Return token at current position of token list while advancing position. If we run out of tokens return TOK_EOF
static Token consume_token(Lexer* lexer) {
    Token token;

    if (lexer->pos < lexer->tokens.size) {
        token = lexer->tokens.arr[lexer->pos];
        lexer->pos += 1;
    }
    else token = (Token) {.type = TOK_EOF};

    return token;
}

Program* get_ast(Lexer* lexer) {
    // Allocate
    Program* program = malloc(sizeof(Program));
    if (program == NULL) {
        fprintf(stderr, "Error: Could not allocate memory for program\n");

        return NULL;
    }

    // Expect function
    Function* function = parse_function(lexer);
    if (function == NULL) {
        free(program);
        return NULL;
    }

    program->function = function;

    // Expect EOF
    if (!expect_token(lexer, TOK_EOF, NULL)) {
        free_ast(program);
        return NULL;
    }

    return program;
}

static Function* parse_function(Lexer* lexer) {
    // Allocate
    Function* function = malloc(sizeof(Function));
    if (function == NULL) {
        fprintf(stderr, "Error: Could not allocate memory for function\n");

        return NULL;
    }

    // Expect 'int', identifier, '(', void, ')', '{'
    Token name_token;
    if (!expect_token(lexer, TOK_INT, NULL) ||
        !expect_token(lexer, TOK_IDENT, &name_token) ||
        !expect_token(lexer, TOK_LPAREN, NULL) ||
        !expect_token(lexer, TOK_VOID, NULL) ||
        !expect_token(lexer, TOK_RPAREN, NULL) ||
        !expect_token(lexer, TOK_LBRACE, NULL)) {
            free(function);
            return NULL;
    }

    strncpy(function->name, name_token.identifier, TOKEN_IDENTIFIER_LENGTH);
    
    // Expect a statement
    Statement* statement = parse_statement(lexer);
    if (statement == NULL) {
        free(function);
        return NULL;
    }

    // Expect '}'
    if (!expect_token(lexer, TOK_RBRACE, NULL)) {
        free_expression(statement->ret.value);
        free(statement);
        free(function);
        return NULL;
    }

    function->body = statement;
    return function;
}

static Statement* parse_statement(Lexer* lexer) {
    // Allocate
    Statement* statement = malloc(sizeof(Statement));
    if (statement == NULL) {
        fprintf(stderr, "Error: Could not allocate memory for statement\n");
        
        return NULL;
    }

    // Expect 'return'
    if (!expect_token(lexer, TOK_RETURN, NULL)) {
        free(statement);
        return NULL;
    }

    // Expect an expression
    Expression* exp = parse_expression(lexer);
    if (exp == NULL) {
        free(statement);
        return NULL;
    }

    // Expect ';'
    if (!expect_token(lexer, TOK_SEMI, NULL)) {
        free_expression(exp);
        free(statement);
        return NULL;
    }

    statement->type = STATEMENT_RETURN;
    statement->ret.value = exp;
    return statement;
}

static Expression* parse_expression(Lexer* lexer) {
    // Allocate
    Expression* exp = malloc(sizeof(Expression));
    if (exp == NULL) {
        fprintf(stderr, "Error: Could not allocate memory for expression\n");
        
        return NULL;
    }

    // Peek
    TokType next = peek_token_type(lexer);
    
    // Parse based on type
    if (next == TOK_CONST) {
        exp->type = EXP_CONST;
        exp->constant = consume_token(lexer).value;

        return exp;
    }
    else if (next == TOK_HYPHEN || next == TOK_TILDE) {
        // Expect unary operation
        exp->type = EXP_UNOP;
        exp->unop = parse_unop(lexer);
        if (exp->unop == NULL) {
            free(exp);
            return NULL;
        }

        return exp;
    }
    else if (next == TOK_LPAREN) {
        consume_token(lexer);

        // Expect an inner expression
        free(exp);
        exp = parse_expression(lexer);
        if (exp == NULL) {
            return NULL;
        }

        // Expect ')'
        if (!expect_token(lexer, TOK_RPAREN, NULL)) {
            free_expression(exp);
            return NULL;
        }

        return exp;
    }
    else {
        fprintf(stderr, "Error: Malformed expression\n");

        free(exp);
        return NULL;
    }
}

static Unop* parse_unop(Lexer* lexer) {
    // Allocate 
    Unop* unop = malloc(sizeof(Unop));
    if (unop == NULL) {
        fprintf(stderr, "Error: Could not allocate memory for unary operation\n");
        
        return NULL;
    }

    // Get unop type
    Token unop_token = consume_token(lexer);

    switch(unop_token.type) {
        case(TOK_HYPHEN): unop->type = UNOP_NEGATE; break;
        case(TOK_TILDE): unop->type = UNOP_COMPLEMENT; break;

        default:
            fprintf(stderr, "Error: Unrecognized unary operation\n");
            
            free(unop);
            return NULL;
    }

    // Expect expression
    Expression* exp = parse_expression(lexer);
    if (exp == NULL) {
        free(unop);
        return NULL;
    }

    unop->value = exp;

    return unop;
}

static void free_expression(Expression* exp) {
    if (exp->type == EXP_CONST) {
        free(exp);
    }
    else if (exp->type == EXP_UNOP) {
        free_expression(exp->unop->value);
        free(exp->unop);
        free(exp);
    }
}

void free_ast(Program* program) {
    free_expression(program->function->body->ret.value);
    free(program->function->body);
    free(program->function);
    free(program);
}

static void pretty_print_unop(Unop* unop) {
    switch(unop->type) {
        case(UNOP_COMPLEMENT):
            printf("Complement("); break;
        case(UNOP_NEGATE):
            printf("Negate("); break;
    }

    pretty_print_expression(unop->value);

    printf(")");
}

static void pretty_print_expression(Expression* exp) {
    switch(exp->type) {
        case(EXP_CONST):
            printf("Constant(%d)", exp->constant); break;
        case(EXP_UNOP):
            pretty_print_unop(exp->unop); break;
    }
}

void pretty_print(Program* program) {
    printf("Program(\n");
    printf("\tFunction(\n");
    printf("\t\tname='%s'\n", program->function->name);
    printf("\t\tbody=Return(\n");
    printf("\t\t\t"); pretty_print_expression(program->function->body->ret.value); printf("\n");
    printf("\t\t)\n");
    printf("\t)\n");
    printf(")\n");
}