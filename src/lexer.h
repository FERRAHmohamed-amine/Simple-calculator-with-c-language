#ifndef LEXER_H
#define LEXER_H

#include <stdbool.h>
#include <stddef.h>

#include "math_ops.h"

/* Maximum number of characters in an expression (excluding the NUL byte). */
#define CALC_MAX_INPUT 1024

/* Maximum number of tokens in one expression, including the final END token. */
#define CALC_MAX_TOKENS 256

typedef enum {
    TOK_NUMBER,
    TOK_IDENT,
    TOK_PLUS,
    TOK_MINUS,
    TOK_STAR,
    TOK_SLASH,
    TOK_PERCENT,
    TOK_CARET,
    TOK_LPAREN,
    TOK_RPAREN,
    TOK_COMMA,
    TOK_BANG,
    TOK_END
} TokenType;

typedef struct {
    TokenType type;
    double number;       /* valid when type == TOK_NUMBER */
    char text[32];       /* identifier spelling, NUL terminated */
    size_t pos;          /* 0-based byte offset in the source expression */
} Token;

typedef struct {
    Token items[CALC_MAX_TOKENS];
    size_t count;
} TokenList;

/*
 * Convert an expression into tokens.  Returns true on success.  On failure,
 * err is filled with a syntax/overflow error and the token list is empty.
 */
bool lexer_tokenize(const char *input, TokenList *tokens, CalcError *err);

/* Human-readable token description used by parser error messages. */
const char *lexer_token_name(TokenType type);

#endif /* LEXER_H */
