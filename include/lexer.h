#ifndef LEXER_H
#define LEXER_H

#include "lexer.h"
#include <stdio.h>

#define TOKEN_IDENTIFIER_LENGTH 64

typedef enum {
    TOK_IDENT,
    
    TOK_LPAREN,
    TOK_RPAREN,
    
    TOK_LBRACE,
    TOK_RBRACE,

    TOK_INT,
    TOK_VOID,
    TOK_MAIN,

    TOK_SEMI,

    TOK_EOF,
} TokType;

typedef struct {
    TokType type;

    int value;
    char indentifier[TOKEN_IDENTIFIER_LENGTH];

    int row, col; // For debugging
} Token;

// Dynamic array for tokens (the token list)
typedef struct {
    Token* arr;

    int size;
    int capacity;
} TokArray;

TokArray get_token_list(const char* path);

#endif