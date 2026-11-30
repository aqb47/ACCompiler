#include "../include/parser.h"
#include "../include/lexer.h"

static TokType peek_token_type(TokArray* tokens);
static Token consume_token(TokArray* tokens);
static void expect_token(TokArray* tokens, TokType type);

int get_ast(Program* program, TokArray* tokens) {

}