#include "../include/lexer.h"

#include <ctype.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

static char* get_file_string(const char* path);
static int TokArray_append(TokArray* tokarr, Token token);
static void print_token_list(TokArray token_list);
static TokType get_char_toktype(char c);

// Get malloc'd buffer from file
static char* get_file_string(const char* path) {
    FILE* file = fopen(path, "rb");
    if (file == NULL) {
        return NULL;
    }

    fseek(file, 0, SEEK_END);
    int size = ftell(file);

    rewind(file);

    char* buf = malloc(sizeof(char) * (size + 1));

    int read = fread(buf, 1, size, file);
    if (read != size) {
        free(buf);
        fclose(file);

        return NULL;
    }

    buf[size] = '\0';
    fclose(file);

    return buf;
}

// Initialize dynamic token list
int TokArray_init(TokArray* tokarr) {
    tokarr->arr = malloc(sizeof(Token));
    if (tokarr->arr == NULL) {
        return 1;
    }

    tokarr->size = 0;
    tokarr->capacity = 1;

    return 0;
}

// Add a token to the list, resizing if necessary
static int TokArray_append(TokArray* tokarr, Token token) {
    if (tokarr->size >= tokarr->capacity) {
        Token* temp = realloc(tokarr->arr, sizeof(Token) * 2 * tokarr->capacity);
        if (temp == NULL) {
            return 1;         
        }

        tokarr->capacity *= 2;

        tokarr->arr = temp;
    }

    tokarr->arr[tokarr->size] = token;
    (tokarr->size)++;

    return 0;
}

// Get a token type of keyword corresponding to string, TOK_ERR if string is not a keyword
static TokType get_keyword_toktype(char* str) {
    if (strcmp(str, "main") == 0) return TOK_MAIN;
    if (strcmp(str, "void") == 0) return TOK_VOID;
    if (strcmp(str, "int") == 0) return TOK_INT;

    return TOK_ERR;
}

// Get single character token type corresponding to a character, TOK_ERR if the character does not match a single character token
static TokType get_char_toktype(char c) {
    switch (c) {
        case('('): return TOK_LPAREN;
        case(')'): return TOK_RPAREN;

        case('{'): return TOK_LBRACE;
        case('}'): return TOK_RBRACE;

        case(';'): return TOK_SEMI;

        case('\0'): return TOK_EOF;
    }

    return TOK_ERR;
}

// Read source file at path, tokenize the file string, and put tokens into a dynamic array representing token list
int get_token_list(TokArray* token_list, const char* path) {
    char* file_string = get_file_string(path);

    int idx = 0, row = 1, col = 1;

    while(file_string[idx]) {
        // If input starts with whitespace
        if (isspace(file_string[idx])) {
            if (file_string[idx] == '\n') {
                row++;
                col = 1;
            }
            else col++;

            // Trim whitespace from start
            idx++;
            continue;
        }

        // We might have a token
        int is_identifier = 0;
        int has_digit = 0, has_alpha = 0;

        Token cur_token = {.row = row, .col = col};
        memset(cur_token.identifier, 0, TOKEN_IDENTIFIER_LENGTH);

        is_identifier = get_char_toktype(file_string[idx]) == TOK_ERR;

        if (!is_identifier) cur_token.type = get_char_toktype(file_string[idx]);
        
        // Check for invalid character at start of identifier
        else if (is_identifier && !(isalnum(file_string[idx]) || file_string[idx] == '_')) {
            cur_token.type = TOK_ERR;
            is_identifier = 0;

            fprintf(stderr, "Illegal character '%c' at start of identifier\n", file_string[idx]);
        }

        char text[TOKEN_IDENTIFIER_LENGTH];
        memset(text, 0, TOKEN_IDENTIFIER_LENGTH);

        if (is_identifier) {
            int i;

            // Keep going through string while we have alphanumeric character or '_'
            for (i = idx; i - idx < TOKEN_IDENTIFIER_LENGTH && file_string[i] && (isalnum(file_string[i]) || file_string[i] == '_'); i++) {
                has_alpha += isalpha(file_string[i]) || file_string[i] == '_';
                has_digit += isdigit(file_string[i]);

                text[i - idx] = file_string[i];
            }

            // Invalid identfier due to an illegal character inside identifier
            if (!(isalnum(file_string[i]) || file_string[i] == '_' || file_string[i] == '\0' || isspace(file_string[i]) || get_char_toktype(file_string[i]) != TOK_ERR)) {
                cur_token.type = TOK_ERR; 
                fprintf(stderr, "Illegal character '%c' inside identifier\n", file_string[i]);
            }

            // Integer constant
            else if (has_digit && !has_alpha) {
                char* endptr;

                cur_token.type = TOK_CONST;
                cur_token.value = (int) strtol(text, &endptr, 10);
            }

            // Then we have an identifier
            else {
                // Invalid identifier due to starting with an integer
                if (isdigit(text[0])) {
                    cur_token.type = TOK_ERR;

                    fprintf(stderr, "Invalid identifier starting with digit\n");
                }

                // Valid identifier
                else {
                    strncpy(cur_token.identifier, text, TOKEN_IDENTIFIER_LENGTH);

                    // Check if it matches a keyword
                    TokType type = get_keyword_toktype(text);

                    if (type != TOK_ERR) cur_token.type = type;
                    else cur_token.type = TOK_IDENT;
                }
            }

            col += i - idx;
            idx = i - 1;
        }

        if (cur_token.type == TOK_ERR) {
            fprintf(stderr, "Row: %d, Col: %d\n", row, col);

            free(file_string);
            return 1;
        }

        if (TokArray_append(token_list, cur_token)) {
            fprintf(stderr, "Insufficient memory\n");

            free(file_string);
            return 2;
        }

        idx++;
        col++;
    }

    free(file_string);

    return 0;
}

// Print token list in a single line
static void print_token_list(TokArray token_list) {
    for (int i = 0; i < token_list.size; i++) {
        switch (token_list.arr[i].type) {
            case(TOK_CONST): printf("%d ", token_list.arr[i].value); break;
            case(TOK_IDENT): printf("%s ", token_list.arr[i].identifier); break;
            
            case(TOK_MAIN): printf("main "); break;
            case(TOK_INT): printf("int "); break;
            case(TOK_VOID): printf("void "); break;
            
            case(TOK_LBRACE): printf("{ "); break;
            case(TOK_LPAREN): printf("( "); break;
            case(TOK_RBRACE): printf("} "); break;
            case(TOK_RPAREN): printf(") "); break;
            
            case(TOK_SEMI): printf("; "); break;
            
            case(TOK_ERR): printf("ERR "); break;
            case(TOK_EOF): printf("EOF "); break;
        }
    }
}

// Testing
// int main(void) {
//     TokArray list;
    
//     TokArray_init(&list);

//     get_token_list(&list, "test1.c");

//     print_token_list(list);
    
//     free(list.arr);

//     return 0;
// }