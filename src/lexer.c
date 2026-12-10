#include "../include/lexer.h"

#include <ctype.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

static char* get_file_string(const char* path);
static int TokArray_append(TokArray* tokarr, Token token);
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
    if (buf == NULL) {
        fclose(file);
        return NULL;
    }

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

    tokarr->pos = 0;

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

// Get a token type of keyword corresponding to string, TOK_IDENT if string is not a keyword
static TokType get_keyword_toktype(char* str) {
    if (strcmp(str, "return") == 0) return TOK_RETURN;
    if (strcmp(str, "void") == 0) return TOK_VOID;
    if (strcmp(str, "int") == 0) return TOK_INT;

    return TOK_IDENT;
}

// Get single character token type corresponding to a character, TOK_ERR if the character does not match a single character token
static TokType get_char_toktype(char c) {
    switch (c) {
        case('('): return TOK_LPAREN;
        case(')'): return TOK_RPAREN;

        case('{'): return TOK_LBRACE;
        case('}'): return TOK_RBRACE;

        case('-'): return TOK_HYPHEN;
        case('~'): return TOK_TILDE;

        case(';'): return TOK_SEMI;

        case('\0'): return TOK_EOF;
    }

    return TOK_ERR;
}

// Read source file at path, tokenize the file string, and put tokens into a dynamic array representing token list
int get_token_list(TokArray* token_list, const char* path) {
    char* file_string = get_file_string(path);
    if (file_string == NULL) {
        return 1;
    }

    int idx = 0, row = 1, col = 1;

    while(file_string[idx]) {
        // If input starts with whitespace
        if (isspace((unsigned char) file_string[idx])) {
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

        is_identifier = get_char_toktype(file_string[idx]) == TOK_ERR;

        // Single character token
        if (!is_identifier) { 
            cur_token.type = get_char_toktype(file_string[idx]);
            
            // In case of a single hyphen (-), another hyphen as the next character would indicate a decrement operator (--)
            if (cur_token.type == TOK_HYPHEN) {
                if (get_char_toktype(file_string[idx + 1]) == TOK_HYPHEN) {
                    cur_token.type = TOK_DECREMENT;
                    
                    idx++;
                    col++;
                }
            }

            idx++;
            col++;
        }

        // Check for invalid character at start of identifier
        else if (is_identifier && !(isalnum((unsigned char) file_string[idx]) || file_string[idx] == '_')) {
            cur_token.type = TOK_ERR;
            is_identifier = 0;
            fprintf(stderr, "Error: Illegal character '%c' at start of identifier\n", file_string[idx]);
        }

        // Buffer for identifier name
        char text[TOKEN_IDENTIFIER_LENGTH + 1];
        memset(text, 0, TOKEN_IDENTIFIER_LENGTH + 1);

        if (is_identifier) {
            int i;

            // Keep going through string while we have alphanumeric character or '_'
            for (i = idx; i - idx < TOKEN_IDENTIFIER_LENGTH && file_string[i] && (isalnum((unsigned char) file_string[i]) || file_string[i] == '_'); i++) {
                has_alpha += isalpha(file_string[i]) || file_string[i] == '_';
                has_digit += isdigit(file_string[i]) || has_digit;

                text[i - idx] = file_string[i];
            }

            // Long name
            if (strlen(text) >= TOKEN_IDENTIFIER_LENGTH) {
                cur_token.type = TOK_ERR;
                fprintf(stderr, "Error: Identifier name too long\n");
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
                if (isdigit((unsigned char) text[0])) {
                    cur_token.type = TOK_ERR;
                    fprintf(stderr, "Error: Invalid identifier starting with digit\n");
                }

                // Valid identifier
                else {
                    // Copy identifier name into token
                    strncpy(cur_token.identifier, text, TOKEN_IDENTIFIER_LENGTH);

                    // Check if it matches a keyword
                    cur_token.type = get_keyword_toktype(text);
                }
            }

            col += strlen(text);
            idx = i;
        }

        // In case of an error
        if (cur_token.type == TOK_ERR) {
            fprintf(stderr, "Row: %d, Col: %d\n", row, col);

            free(file_string);
            return 2;
        }

        // Try to append token to list
        if (TokArray_append(token_list, cur_token)) {
            fprintf(stderr, "Error: Insufficient memory\n");

            free(file_string);
            return 3;
        }
    }

    TokArray_append(token_list, (Token) {.type = TOK_EOF, .row = row, .col = col});

    free(file_string);

    return 0;
}

// Print token list in a single line
void print_token_list(TokArray token_list) {
    for (int i = 0; i < token_list.size; i++) {
        switch (token_list.arr[i].type) {
            case(TOK_CONST): printf("%d ", token_list.arr[i].value); break;
            case(TOK_IDENT): printf("%s ", token_list.arr[i].identifier); break;
            
            case(TOK_RETURN): printf("return "); break;
            case(TOK_INT): printf("int "); break;
            case(TOK_VOID): printf("void "); break;
            
            case(TOK_LBRACE): printf("{ "); break;
            case(TOK_LPAREN): printf("( "); break;
            case(TOK_RBRACE): printf("} "); break;
            case(TOK_RPAREN): printf(") "); break;
            
            case(TOK_HYPHEN): printf("- "); break;
            case(TOK_TILDE): printf("~ "); break;
            case(TOK_DECREMENT): printf("-- "); break;

            case(TOK_SEMI): printf("; "); break;
            
            case(TOK_ERR): printf("ERR "); break;
            case(TOK_EOF): printf("EOF "); break;
        }
    }
    printf("\n");
}
