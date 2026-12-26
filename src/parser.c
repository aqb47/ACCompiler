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
static Declaration* parse_declaration(Lexer* lexer);

static Expression* parse_factor(Lexer* lexer);
static Expression* parse_expression(Lexer* lexer, int min_precedence);
static Unop* parse_unop(Lexer* lexer);

static void free_block_body(BlockItemArray* body);
static void free_block_item(BlockItem* item);
static void free_statement(Statement* statement);
static void free_declaration(Declaration* declaration);
static void free_expression(Expression* exp);

static void pretty_print_block_body(BlockItemArray body);
static void pretty_print_statement(Statement* statement);
static void pretty_print_declaration(Declaration* declaration);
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
        case(TOK_TWOAMPERSAND): return "&&";
        case(TOK_TWOPIPE): return "||";
        case(TOK_TWOEQUALS): return "==";
        case(TOK_EXCLAMATIONEQUAL): return "!=";
        case(TOK_EXCLAMATION): return "!";
        case(TOK_LANGLE): return "<";
        case(TOK_RANGLE): return ">";
        case(TOK_LANGLEEQUAL): return "<=";
        case(TOK_RANGLEEQUAL): return ">=";
        case(TOK_EQUAL): return "=";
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
    
    // Expect body
    BlockItemArray_init(&function->body);

    // Keep parsing a block body until we hit a '}'
    while (peek_token_type(lexer) != TOK_RBRACE) {
        // If we reach end of stream without a single closing brace
        if (peek_token_type(lexer) == TOK_EOF) {
            expect_token(lexer, TOK_RBRACE, NULL);

            free_block_body(&function->body);
            free(function);
            return NULL;
        }

        // Allocate block item
        BlockItem* item = malloc(sizeof(BlockItem));
        if (item == NULL) {
            fprintf(stderr, "Error: Could not allocate memory for block item\n");

            free_block_body(&function->body);
            free(function);
            return NULL;
        }

        // If peeked token is an 'int', we have a declaration
        if (peek_token_type(lexer) == TOK_INT) {
            item->type = BLOCKITEM_DECLARATION;
            
            item->d = parse_declaration(lexer);
            if (item->d == NULL) {
                free(item);
                free_block_body(&function->body);
                free(function);
                return NULL;
            }
        }
        // If not, that's a statement
        else {
            item->type = BLOCKITEM_STATEMENT;

            item->s = parse_statement(lexer);
            if (item->s == NULL) {
                free(item);
                free_block_body(&function->body);
                free(function);
                return NULL;
            }
        }

        // Add it to list
        if (BlockItemArray_append(&function->body, item)) {
            fprintf(stderr, "Error: Could not append block item to function body\n");

            free_block_item(item);
            free_block_body(&function->body);
            free(function);
            return NULL;
        }
    }

    consume_token(lexer);

    return function;
}

static Statement* parse_statement(Lexer* lexer) {
    // Allocate
    Statement* statement = malloc(sizeof(Statement));
    if (statement == NULL) {
        fprintf(stderr, "Error: Could not allocate memory for statement\n");
        
        return NULL;
    }

    // Find out what type of statement we have
    if (peek_token_type(lexer) == TOK_RETURN) {
        statement->type = STATEMENT_RETURN;
        consume_token(lexer);
    }
    else if (peek_token_type(lexer) == TOK_SEMI) { 
        statement->type = STATEMENT_NULL;
        consume_token(lexer);
    }
    else statement->type = STATEMENT_EXPRESSION;

    Expression* exp;
    if (statement->type == STATEMENT_RETURN || statement->type == STATEMENT_EXPRESSION) {
        // Expect expression
        exp = parse_expression(lexer, 0);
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
    }
    
    if (statement->type == STATEMENT_RETURN) statement->ret.value = exp;
    else if (statement->type == STATEMENT_EXPRESSION) statement->exp = exp;

    return statement;
}

static Declaration* parse_declaration(Lexer* lexer) {
    // Allocate
    Declaration* declaration = malloc(sizeof(Declaration));
    if (declaration == NULL) {
        fprintf(stderr, "Error: Could not allocate memory for declaration\n");

        return NULL;
    }

    Token name_token;
    // Expect 'int', identifier
    if (!expect_token(lexer, TOK_INT, NULL) ||
        !expect_token(lexer, TOK_IDENT, &name_token)) {
        free(declaration);
        return NULL;
    }

    strncpy(declaration->identfier, name_token.identifier, TOKEN_IDENTIFIER_LENGTH);

    // If the next token is not ';' and is '=', there is an optional intitializer expression
    if (peek_token_type(lexer) != TOK_SEMI) {
        if (!expect_token(lexer, TOK_EQUAL, NULL)) {
            free(declaration);
            return NULL;
        }

        Expression* init = parse_expression(lexer, 0);
        if (init == NULL) {
            free(declaration);
            return NULL;
        }

        // Expect ';' after initializer
        if (!expect_token(lexer, TOK_SEMI, NULL)) {
            free_expression(init);
            free(declaration);
            return NULL;
        }

        declaration->init = init;
    }
    // No initializer, set initializer expression to NULL
    else {
        consume_token(lexer);
        declaration->init = NULL;
    }

    return declaration;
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
    else if (next == TOK_IDENT) {
        exp->type = EXP_VAR;
        
        Token name_token;
        name_token = consume_token(lexer);
        strncpy(exp->identifier, name_token.identifier, TOKEN_IDENTIFIER_LENGTH);

        return exp;
    }
    else if (next == TOK_HYPHEN || next == TOK_TILDE || next == TOK_EXCLAMATION) {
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

        if (next_token_type == TOK_EQUAL) {
            Expression* right = parse_expression(lexer, precedence(next_token_type)); // Right associativity
            if (right == NULL) {
                free_expression(left);
                return NULL;
            }

            // left = Assignment(left, right)
            Expression* assignment_expr = malloc(sizeof(Expression));
            if (assignment_expr == NULL) {
                free_expression(left);
                free_expression(right);
                return NULL;
            }

            assignment_expr->assignment = malloc(sizeof(Assignment));
            if (assignment_expr->assignment == NULL) {
                free(assignment_expr);
                free_expression(left);
                free_expression(right);
                return NULL;
            }

            assignment_expr->type = EXP_ASSIGNMENT;

            assignment_expr->assignment->lvalue = left;
            assignment_expr->assignment->rvalue = right;

            left = assignment_expr;
        }
        else {
            BinopType operator = get_binoptype(next_token_type);

            Expression* right = parse_expression(lexer, precedence(next_token_type) + 1); // Left associativity
            if (right == NULL) {
                free_expression(left);
                return NULL;
            }

            // left = Binop(op, left, right)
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
        }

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
        case(TOK_EXCLAMATION): unop->type = UNOP_LOGNOT; break;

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
    if (exp->type == EXP_CONST || exp->type == EXP_VAR) {
        free(exp);
    }
    else if (exp->type == EXP_ASSIGNMENT) {
        free_expression(exp->assignment->lvalue);
        free_expression(exp->assignment->rvalue);
        free(exp->assignment);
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

static void free_statement(Statement* statement) {
    switch(statement->type) {
        case(STATEMENT_RETURN):
            free_expression(statement->ret.value);
            break;

        case(STATEMENT_EXPRESSION):
            free_expression(statement->exp);
            break;

        default: break;
    }

    free(statement);
}

static void free_declaration(Declaration* declaration) {
    if (declaration->init != NULL) {
        free_expression(declaration->init);
    }

    free(declaration);
}

static void free_block_item(BlockItem* item) {
    switch(item->type) {
        case(BLOCKITEM_STATEMENT):
            free_statement(item->s);
            break;

        case(BLOCKITEM_DECLARATION):
            free_declaration(item->d);
            break;
    }

    free(item);
}

// Free each statement/declaration of block body and the block body itself
static void free_block_body(BlockItemArray* body) {
    for (int i = 0; i < body->size; i++) free_block_item(body->arr[i]);
    free(body->arr);
}

void free_ast(Program* program) {
    free_block_body(&program->function->body);
    free(program->function);
    free(program);
}

static void pretty_print_unop(Unop* unop) {
    switch(unop->type) {
        case(UNOP_COMPLEMENT):
            printf("Complement("); break;
        case(UNOP_NEGATE):
            printf("Negate("); break;
        case(UNOP_LOGNOT):
            printf("LogNot("); break;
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
        case(BINOP_LOGAND):
            printf("LogAnd("); break;
        case(BINOP_LOGOR):
            printf("LogOr("); break;
        case(BINOP_EQUAL):
            printf("Equal("); break;
        case(BINOP_NOTEQUAL):
            printf("NotEqual("); break;
        case(BINOP_LESSTHAN):
            printf("LessThan("); break;
        case(BINOP_GREATERTHAN):
            printf("GreaterThan("); break;
        case(BINOP_LESSTHANOREQUAL):
            printf("LessThanOrEqual("); break;
        case(BINOP_GREATERTHANOREQUAL):
            printf("GreaterThanOrEqual("); break;
    }

    pretty_print_expression(binop->lhs);
    printf(",");
    pretty_print_expression(binop->rhs);

    printf(")");
}

static void pretty_print_statement(Statement* statement) {
    printf("Statement(");
    switch(statement->type) {
        case(STATEMENT_NULL):
            printf("Null");
            break;
        case(STATEMENT_RETURN):
            printf("Return(");
            pretty_print_expression(statement->ret.value);
            break;
        case(STATEMENT_EXPRESSION):
            pretty_print_expression(statement->exp);
            break;
    }
    printf(")");
}

static void pretty_print_declaration(Declaration* declaration) {
    printf("Declaration(");
    
    printf("%s", declaration->identfier);

    if (declaration->init != NULL) {
        printf(", ");
        pretty_print_expression(declaration->init);
    }

    printf(")");
}

static void pretty_print_block_body(BlockItemArray body) {
    for (int i = 0; i < body.size; i++) {
        switch(body.arr[i]->type) {
            case(BLOCKITEM_STATEMENT):
                pretty_print_statement(body.arr[i]->s);
                break;
            case(BLOCKITEM_DECLARATION):
                pretty_print_declaration(body.arr[i]->d);
                break;
        }

        if (i < body.size - 1) printf(",\n");
    }
}

static void pretty_print_expression(Expression* exp) {
    switch(exp->type) {
        case(EXP_CONST):
            printf("Constant(%d)", exp->constant); break;
        case(EXP_VAR):
            printf("Variable(%s)", exp->identifier); break;
        case(EXP_UNOP):
            pretty_print_unop(exp->unop); break;
        case(EXP_BINOP):
            pretty_print_binop(exp->binop); break;
        case(EXP_ASSIGNMENT):
            printf("Assignment(");
            pretty_print_expression(exp->assignment->lvalue);
            printf(", ");
            pretty_print_expression(exp->assignment->rvalue);
            
            break;
    }
}

static int is_binop(TokType type) {
    return ((int) get_binoptype(type) != -1) || type == TOK_EQUAL;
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
    if (type == TOK_TWOAMPERSAND) return BINOP_LOGAND;
    if (type == TOK_TWOPIPE) return BINOP_LOGOR;
    if (type == TOK_TWOEQUALS) return BINOP_EQUAL;
    if (type == TOK_EXCLAMATIONEQUAL) return BINOP_NOTEQUAL;
    if (type == TOK_LANGLE) return BINOP_LESSTHAN;
    if (type == TOK_RANGLE) return BINOP_GREATERTHAN;
    if (type == TOK_LANGLEEQUAL) return BINOP_LESSTHANOREQUAL;
    if (type == TOK_RANGLEEQUAL) return BINOP_GREATERTHANOREQUAL;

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

        case(TOK_LANGLE): return 70;
        case(TOK_RANGLE): return 70;
        case(TOK_LANGLEEQUAL): return 70;
        case(TOK_RANGLEEQUAL): return 70;

        case(TOK_TWOEQUALS): return 60;
        case(TOK_EXCLAMATIONEQUAL): return 60;

        case(TOK_TWOAMPERSAND): return 20;
        case(TOK_TWOPIPE): return 10;

        case(TOK_EQUAL): return 2;

        default: return -1;
    }
}

void pretty_print(Program* program) {
    printf("Program(\n");
    printf("Function(\n");
    printf("name='%s'\n", program->function->name);
    printf("body=(\n");
    pretty_print_block_body(program->function->body); printf("\n");
    printf(")\n");
    printf(")\n");
    printf(")\n");
}