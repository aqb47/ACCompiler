#include "../include/parser.h"
#include "../include/lexer.h"

#include <stdio.h>
#include <stdlib.h>

// Prototypes
static const char* tok_name(TokType type);
static int is_binop(TokType type);
static int precedence(TokType type);
static BinopType get_binoptype(TokType type);

static TokType peek_token_type(Lexer* lexer);
static Token consume_token(Lexer* lexer);
static int expect_token(Lexer* lexer, TokType want, Token* into);

static Function* parse_function(Lexer* lexer);
static Statement* parse_statement(Lexer* lexer);
static Expression* parse_factor(Lexer* lexer);
static Expression* parse_expression(Lexer* lexer, int min_precedence);
static Unop* parse_unop(Lexer* lexer);

static void free_expression(Expression* exp);

static void pretty_print_expression(Expression* exp);
static void pretty_print_unop(Unop* unop);
static void pretty_print_binop(Binop* binop);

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
        case(TOK_PLUS): return "+";
        case(TOK_ASTERISK): return "*";
        case(TOK_FSLASH): return "/";
        case(TOK_PERCENT): return "%";
        case(TOK_AMPERSAND): return "&";
        case(TOK_PIPE): return "|";
        case(TOK_CARET): return "^";
        case(TOK_LSHIFT): return "<<";
        case(TOK_RSHIFT): return ">>";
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
    Expression* exp = parse_expression(lexer, 0);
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

static Expression* parse_factor(Lexer* lexer) {
    // Allocate
    Expression* exp = malloc(sizeof(Expression));
    if (exp == NULL) {
        fprintf(stderr, "Error: Could not allocate memory for factor in expression\n");
        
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
        exp = parse_expression(lexer, 0);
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
        fprintf(stderr, "Error: Malformed factor in expression\n");

        free(exp);
        return NULL;
    }
}

static Expression* parse_expression(Lexer* lexer, int min_precedence) {
    Expression* left = parse_factor(lexer);
    if (left == NULL) return NULL;

    TokType next_token_type = peek_token_type(lexer);

    while(is_binop(next_token_type) && precedence(next_token_type) >= min_precedence) {
        consume_token(lexer);
        BinopType operator = get_binoptype(next_token_type);

        Expression* right = parse_expression(lexer, precedence(next_token_type) + 1);
        if (right == NULL) {
            free_expression(left);
            return NULL;
        }

        Expression* binop_expr = malloc(sizeof(Expression));
        if (binop_expr == NULL) {
            free_expression(left);
            free_expression(right);
            return NULL;
        }

        binop_expr->binop = malloc(sizeof(Binop));
        if (binop_expr->binop == NULL) {
            free(binop_expr);
            free_expression(left);
            free_expression(right);
            return NULL;
        }

        binop_expr->type = EXP_BINOP;
        binop_expr->binop->type = operator;

        binop_expr->binop->lhs = left;
        binop_expr->binop->rhs = right;

        left = binop_expr;

        next_token_type = peek_token_type(lexer);
    }

    return left;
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

    // Expect factor
    Expression* exp = parse_factor(lexer);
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
    else if (exp->type == EXP_BINOP) {
        free_expression(exp->binop->lhs);
        free_expression(exp->binop->rhs);
        free(exp->binop);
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

static void pretty_print_binop(Binop* binop) {
    switch(binop->type) {
        case(BINOP_ADD): 
            printf("Add("); break;
        case(BINOP_SUB):
            printf("Subtract("); break;
        case(BINOP_MUL):
            printf("Multiply("); break;
        case(BINOP_DIV):
            printf("Divide("); break;
        case(BINOP_MOD):
            printf("Modulus("); break;
        case(BINOP_AND):
            printf("And("); break;
        case(BINOP_OR):
            printf("Or("); break;
        case(BINOP_XOR):
            printf("Xor("); break;
        case(BINOP_LSHIFT):
            printf("LShift("); break;
        case(BINOP_RSHIFT):
            printf("RShift("); break;
    }

    pretty_print_expression(binop->lhs);
    printf(",");
    pretty_print_expression(binop->rhs);

    printf(")");
}

static void pretty_print_expression(Expression* exp) {
    switch(exp->type) {
        case(EXP_CONST):
            printf("Constant(%d)", exp->constant); break;
        case(EXP_UNOP):
            pretty_print_unop(exp->unop); break;
        case(EXP_BINOP):
            pretty_print_binop(exp->binop); break;
    }
}

static int is_binop(TokType type) {
    return 
    type == TOK_PLUS || type == TOK_HYPHEN || type == TOK_ASTERISK || type == TOK_FSLASH || type == TOK_PERCENT || 
    type == TOK_AMPERSAND || type == TOK_PIPE || type == TOK_CARET || type == TOK_LSHIFT || type == TOK_RSHIFT;
}

static BinopType get_binoptype(TokType type) {
    if (type == TOK_PLUS) return BINOP_ADD;
    if (type == TOK_HYPHEN) return BINOP_SUB;
    if (type == TOK_ASTERISK) return BINOP_MUL;
    if (type == TOK_FSLASH) return BINOP_DIV;
    if (type == TOK_PERCENT) return BINOP_MOD;
    if (type == TOK_PIPE) return BINOP_OR;
    if (type == TOK_AMPERSAND) return BINOP_AND;
    if (type == TOK_CARET) return BINOP_XOR;
    if (type == TOK_LSHIFT) return BINOP_LSHIFT;
    if (type == TOK_RSHIFT) return BINOP_RSHIFT;

    return -1;
}

static int precedence(TokType type) {
    switch(type) {
        case(TOK_PLUS): return 90;
        case(TOK_HYPHEN): return 90;

        case(TOK_ASTERISK): return 100;
        case(TOK_FSLASH): return 100;
        case(TOK_PERCENT): return 100;

        case(TOK_LSHIFT): return 80;
        case(TOK_RSHIFT): return 80;

        case(TOK_AMPERSAND): return 50;
        case(TOK_CARET): return 40;
        case(TOK_PIPE): return 30;

        default: return -1;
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