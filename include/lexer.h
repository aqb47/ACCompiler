#ifndef LEXER_H
#define LEXER_H

#include <stdlib.h>
#include <stdio.h>
#include <string.h>

#define TOKEN_IDENTIFIER_LENGTH 64

typedef enum {
    TOK_IDENT,
    TOK_CONST,

    TOK_LPAREN,
    TOK_RPAREN,
    
    TOK_LBRACE,
    TOK_RBRACE,

    TOK_HYPHEN, 
    TOK_TILDE, // ~
    TOK_DECREMENT, // --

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

// Dynamic array for tokens (the token list)
typedef struct {
    Token* arr;

    int size;
    int capacity;

    int pos; // Current index during traversal
} TokArray;

// How to use ->
//     TokArray list;
//     TokArray_init(&list);
//     get_token_list(&list, "test1.c");
//     free(list.arr);
int get_token_list(TokArray* token_list, const char* path);
int TokArray_init(TokArray* tokarr);

// For testing
void print_token_list(TokArray token_list);

#endif