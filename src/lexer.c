#include "../include/lexer.h"

#include <ctype.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

static char* get_file_string(const char* path);
static TokArray TokArray_init(void);
static int TokArray_append(TokArray* tokarr, Token token);
static void print_token_list(TokArray token_list);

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
static TokArray TokArray_init(void) {
    TokArray tokarr;
    tokarr.arr = malloc(sizeof(Token));
    tokarr.size = 0;
    tokarr.capacity = 1;

    return tokarr;
}

// Add a token to the list, resizing if necessary
static int TokArray_append(TokArray* tokarr, Token token) {
    if (tokarr->size >= tokarr->capacity) {
        Token* temp = malloc(sizeof(Token) * 2 * tokarr->capacity);
        if (temp == NULL) {
            return 1;         
        }

        tokarr->capacity *= 2;

        free(tokarr->arr);
        tokarr->arr = temp;
    }

    tokarr->arr[tokarr->size] = token;
    tokarr->size++;

    return 0;
}

// Get a token type of keyword corresponding to string, TOK_ERR if string is not a keyword
static TokType get_keyword_toktype(char* str) {
    if (strcmp(str, "main") == 0) return TOK_MAIN;
    if (strcmp(str, "void") == 0) return TOK_VOID;
    if (strcmp(str, "int") == 0) return TOK_INT;

    return TOK_ERR;
}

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

        if (file_string[idx] == '(') {
            cur_token.type = TOK_LPAREN;
        }
        else if (file_string[idx] == ')') {
            cur_token.type = TOK_RPAREN;
        }
        else if (file_string[idx] == '{') {
            cur_token.type = TOK_LBRACE;
        }
        else if (file_string[idx] == '}') {
            cur_token.type = TOK_RBRACE;
        }
        else if (file_string[idx] == ';') {
            cur_token.type = TOK_SEMI;
        }
        
        else {
            is_identifier = 1;
        }

        // Check for invalid character
        if (is_identifier && !(isalnum(file_string[idx]) || file_string[idx] == '_')) {
            cur_token.type = TOK_ERR;
            is_identifier = 0;

            fprintf(stderr, "Unrecognized character\n");
        }

        char text[TOKEN_IDENTIFIER_LENGTH];
        if (is_identifier) {
            int i;

            // Keep going through string while we have alphanumeric character or '_'
            for (i = idx; i - idx < TOKEN_IDENTIFIER_LENGTH && file_string[i] && (isalnum(file_string[i]) || file_string[i] == '_'); i++) {
                has_alpha += isalpha(file_string[i]) || file_string[i] == '_';
                has_digit += isdigit(file_string[i]);

                text[i - idx] = file_string[i];
            }

            // Integer constant
            if (has_digit && !has_alpha) {
                char* endptr;

                cur_token.type = TOK_CONST;
                cur_token.value = (int) strtol(text, &endptr, 10);
            }

            // Then we have an identifier
            else if (has_alpha && has_digit) {
                // Invalid identifier
                if (isdigit(text[0])) {
                    cur_token.type = TOK_ERR;

                    fprintf(stderr, "Invalid identifier\n");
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

            idx = i;
        }

        if (cur_token.type == TOK_ERR) {
            fprintf(stderr, "Row: %d, Col: %d\n", row, col);
            return 1;
        }

        if (TokArray_append(token_list, cur_token)) {
            fprintf(stderr, "Insufficient memory\n");
            return 2;
        }

        idx++;
        col++;
    }

    return 0;
}

static void print_token_list(TokArray token_list) {
    for (int i = 0; i < token_list.size; i++) {
        printf("Enum: %d ", token_list.arr[i].type);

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

int main(void) {
    TokArray list = TokArray_init();

    get_token_list(&list, "test1.c");

    print_token_list(list);
    free(list.arr);

    return 0;
}