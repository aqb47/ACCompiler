#ifndef LEXER_H
#define LEXER_H

#include <stdlib.h>
#include <stdio.h>
#include <string.h>

#include "da.h"

#define TOKEN_IDENTIFIER_LENGTH 64

typedef enum {
    TOK_IDENT,
    TOK_CONST,

    TOK_LPAREN, // (
    TOK_RPAREN, // )
    
    TOK_LBRACE, // {
    TOK_RBRACE, // }

    TOK_HYPHEN, // -
    TOK_TILDE, // ~
    TOK_DECREMENT, // --

    TOK_PLUS,
    TOK_ASTERISK,
    TOK_FSLASH,
    TOK_PERCENT,

    TOK_PIPE, // |
    TOK_AMPERSAND, // &
    TOK_CARET, // ^

    TOK_LSHIFT, // <<
    TOK_RSHIFT, // >>

    TOK_EXCLAMATION, // !
    TOK_TWOAMPERSAND, // &&
    TOK_TWOPIPE, // ||
    
    TOK_TWOEQUALS, // ==
    TOK_EXCLAMATIONEQUAL, // !=

    TOK_LANGLE, // <
    TOK_RANGLE, // >
    TOK_LANGLEEQUAL, // <=
    TOK_RANGLEEQUAL, // >=

    TOK_EQUAL, // =

    TOK_INT,
    TOK_VOID,
    TOK_RETURN,

    TOK_SEMI,

    TOK_EOF,

    TOK_ERR
} TokType;

typedef struct {
    TokType type;

    int value;
    char identifier[TOKEN_IDENTIFIER_LENGTH];

    int row, col; // For debugging
} Token;

DA_DEFINE(Token, TokArray)

typedef struct {
    TokArray tokens;
    int pos;
} Lexer;

// How to use ->
//     Lexer lexer;
//     Lexer_init(&lexer);
//     get_token_list(&lexer, "test1.c");
//     free(lexer.tokens.arr);
int get_token_list(Lexer* lexer, const char* path);
int Lexer_init(Lexer* lexer);

// For testing
void print_token_list(TokArray token_list);

#endif