#include "lexer.h"

#include <ctype.h>
#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/*
 * Scan a decimal number starting at input[start].  The caller guarantees that
 * input[start] is a digit, or a '.' followed by a digit.
 *
 * Scientific notation is consumed only when 'e'/'E' is followed by an
 * optional sign and at least one digit.  That rule lets "2e3" mean 2000 while
 * "2e" still tokenizes as number 2 followed by the constant e (2 * e).
 */
static bool scan_number(const char *input, size_t length, size_t start,
                        size_t *end_out, double *value_out, CalcError *err)
{
    char buffer[128];
    char *parse_end = NULL;
    size_t j = start;
    size_t literal_length;
    double value;

    while (j < length && isdigit((unsigned char)input[j])) {
        j++;
    }

    if (j < length && input[j] == '.') {
        j++;
        while (j < length && isdigit((unsigned char)input[j])) {
            j++;
        }
    }

    if (j < length && (input[j] == 'e' || input[j] == 'E')) {
        size_t k = j + 1;
        if (k < length && (input[k] == '+' || input[k] == '-')) {
            k++;
        }
        if (k < length && isdigit((unsigned char)input[k])) {
            k++;
            while (k < length && isdigit((unsigned char)input[k])) {
                k++;
            }
            j = k;
        }
    }

    literal_length = j - start;
    if (literal_length >= sizeof(buffer)) {
        calc_error_set(err, CALC_ERR_SYNTAX,
                       "Syntax error: number literal is too long");
        return false;
    }

    memcpy(buffer, input + start, literal_length);
    buffer[literal_length] = '\0';

    errno = 0;
    value = strtod(buffer, &parse_end);
    if (parse_end == buffer || *parse_end != '\0') {
        calc_error_set(err, CALC_ERR_SYNTAX,
                       "Syntax error: invalid number literal");
        return false;
    }
    if (errno == ERANGE && (isinf(value) || value == 0.0)) {
        calc_error_set(err, CALC_ERR_OVERFLOW,
                       "Overflow: number literal is out of range");
        return false;
    }

    *end_out = j;
    *value_out = value;
    return true;
}

bool lexer_tokenize(const char *input, TokenList *tokens, CalcError *err)
{
    size_t length;
    size_t i = 0;

    calc_error_clear(err);
    if (input == NULL || tokens == NULL) {
        calc_error_set(err, CALC_ERR_SYNTAX,
                       "Internal error: missing expression input");
        return false;
    }

    tokens->count = 0;
    length = strlen(input);
    if (length > CALC_MAX_INPUT) {
        calc_error_set(err, CALC_ERR_SYNTAX,
                       "Syntax error: expression is too long");
        return false;
    }

    while (i < length) {
        unsigned char c = (unsigned char)input[i];
        Token *token;

        if (isspace(c)) {
            i++;
            continue;
        }

        /* Keep one slot free for the mandatory TOK_END token. */
        if (tokens->count >= CALC_MAX_TOKENS - 1) {
            calc_error_set(err, CALC_ERR_SYNTAX,
                           "Syntax error: expression has too many tokens");
            tokens->count = 0;
            return false;
        }

        if (isdigit(c) || (c == '.' && i + 1 < length &&
                           isdigit((unsigned char)input[i + 1]))) {
            size_t end = i;
            double value = 0.0;

            if (!scan_number(input, length, i, &end, &value, err)) {
                tokens->count = 0;
                return false;
            }

            token = &tokens->items[tokens->count++];
            token->type = TOK_NUMBER;
            token->number = value;
            token->text[0] = '\0';
            token->pos = i;
            i = end;
            continue;
        }

        if (isalpha(c)) {
            size_t start = i;
            size_t ident_length;

            while (i < length && isalpha((unsigned char)input[i])) {
                i++;
            }
            ident_length = i - start;
            if (ident_length >= sizeof(token->text)) {
                calc_error_set(err, CALC_ERR_SYNTAX,
                               "Syntax error: identifier is too long");
                tokens->count = 0;
                return false;
            }

            token = &tokens->items[tokens->count++];
            token->type = TOK_IDENT;
            token->number = 0.0;
            memcpy(token->text, input + start, ident_length);
            token->text[ident_length] = '\0';
            token->pos = start;
            continue;
        }

        token = &tokens->items[tokens->count++];
        token->number = 0.0;
        token->text[0] = '\0';
        token->pos = i;

        switch (input[i]) {
        case '+': token->type = TOK_PLUS;    break;
        case '-': token->type = TOK_MINUS;   break;
        case '*': token->type = TOK_STAR;    break;
        case '/': token->type = TOK_SLASH;   break;
        case '%': token->type = TOK_PERCENT; break;
        case '^': token->type = TOK_CARET;   break;
        case '(': token->type = TOK_LPAREN;  break;
        case ')': token->type = TOK_RPAREN;  break;
        case ',': token->type = TOK_COMMA;   break;
        case '!': token->type = TOK_BANG;    break;
        default: {
            char message[160];
            if (isprint(c)) {
                snprintf(message, sizeof(message),
                         "Syntax error: unexpected character '%c' at position %zu",
                         (char)c, i + 1);
            } else {
                snprintf(message, sizeof(message),
                         "Syntax error: unexpected character 0x%02X at position %zu",
                         (unsigned int)c, i + 1);
            }
            calc_error_set(err, CALC_ERR_SYNTAX, message);
            tokens->count = 0;
            return false;
        }
        }
        i++;
    }

    /* Sentinel token: placing END in the list simplifies parser lookahead. */
    tokens->items[tokens->count].type = TOK_END;
    tokens->items[tokens->count].number = 0.0;
    tokens->items[tokens->count].text[0] = '\0';
    tokens->items[tokens->count].pos = length;
    tokens->count++;
    return true;
}

const char *lexer_token_name(TokenType type)
{
    switch (type) {
    case TOK_NUMBER:  return "number";
    case TOK_IDENT:   return "identifier";
    case TOK_PLUS:    return "'+'";
    case TOK_MINUS:   return "'-'";
    case TOK_STAR:    return "'*'";
    case TOK_SLASH:   return "'/'";
    case TOK_PERCENT: return "'%'";
    case TOK_CARET:   return "'^'";
    case TOK_LPAREN:  return "'('";
    case TOK_RPAREN:  return "')'";
    case TOK_COMMA:   return "','";
    case TOK_BANG:    return "'!'";
    case TOK_END:     return "end of expression";
    }
    return "unknown token";
}
