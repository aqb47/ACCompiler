#include "../include/parser.h"
#include "../include/lexer.h"

static TokType peek_token_type(TokArray* tokens);
static Token consume_token(TokArray* tokens);
static int expect_token(TokArray* tokens, TokType type);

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

// Consume current position token of token list and check if it matches with expected type. 0 means token type matches, 1 means token type does not match
int expect_token(TokArray* tokens, TokType type) {
    Token consumed = consume_token(tokens);

    if (consumed.type == type) return 0;
    else return 1;
}

Program* get_ast(TokArray* tokens) {
    // Allocate
    Program* program = malloc(sizeof(Program));
    if (program == NULL) return NULL;

    // Expect a function
    Function* function = parse_function(tokens);
    if (function == NULL) {
        free(program);
        return NULL;
    }

    // If tokens remain
    if (tokens->pos < tokens->size - 1) {
        free(program);
        return NULL;
    }

    program->function = function;
    return program;
}

Function* parse_function(TokArray* tokens) {
    // Allocate
    Function* function = malloc(sizeof(Function));
    if (function == NULL) return NULL;

    // Expect 'int'
    Token token = consume_token(tokens);
    if (token.type != TOK_INT) {
        free(function);
        return NULL;
    }

    // Expect function name as identifier
    token = consume_token(tokens);
    if (token.type != TOK_IDENT) {
        free(function);
        return NULL;
    }

    strncpy(function->name, token.identifier, TOKEN_IDENTIFIER_LENGTH);

    // Expect '('
    token = consume_token(tokens);
    if (token.type != TOK_LPAREN) {
        free(function);
        return NULL;
    }

    // Expect 'void'
    token = consume_token(tokens);
    if (token.type != TOK_VOID) {
        free(function);
        return NULL;
    }

    // Expect ')'
    token = consume_token(tokens);
    if (token.type != TOK_RPAREN) {
        free(function);
        return NULL;
    }
    
    // Expect a statement
    Statement* statement = parse_statement(tokens);
    if (statement == NULL) {
        free(function);
        return NULL;
    }

    function->body = statement;
    return function;
}

Statement* parse_statement(TokArray* tokens) {
    // Allocate
    Statement* statement = malloc(sizeof(Statement));
    if (statement == NULL) return NULL;

    // Expect 'return'
    Token token = consume_token(tokens);
    if (token.type != TOK_RETURN) {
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
    token = consume_token(tokens);
    if (token.type != TOK_SEMI) {
        free(statement);
        free(exp);
        return NULL;
    }

    statement->type = STATEMENT_RETURN;
    statement->ret.value = exp;
    return statement;
}

Expression* parse_expression(TokArray* tokens) {
    // Allocate
    Expression* exp = malloc(sizeof(Expression));
    if (exp == NULL) return NULL;
    
    // Expect a constant
    Token token = consume_token(tokens);
    if (token.type != TOK_CONST) {
        free(exp);
        return NULL;
    }

    exp->type = EXP_CONST;
    exp->constant = token.value;
    return exp;
}