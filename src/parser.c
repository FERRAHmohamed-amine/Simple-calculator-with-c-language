#include "parser.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>

#include "lexer.h"

/* ====================================================================== */
/*  Recursive-descent grammar                                             */
/*                                                                        */
/*  expression -> term ( ('+' | '-') term )*                              */
/*  term       -> unary ( ('*' | '/' | '%') unary                        */
/*                       | implicit-multiply unary )*                     */
/*  unary      -> ('+' | '-') unary | power                               */
/*  power      -> postfix ( '^' unary )?          (right associative)     */
/*  postfix    -> primary ( '!' )*                                        */
/*  primary    -> NUMBER                                                  */
/*              | IDENT '(' arguments ')'         (function call)         */
/*              | constant / Ans / MR                                     */
/*              | '(' expression ')'                                      */
/*                                                                        */
/*  Implicit multiplication is recognised when an identifier or '('       */
/*  immediately follows a factor, as in 2pi, 3(4+5), 2sin(30).  It has the */
/*  same precedence as explicit '*' and '/', evaluated left to right.     */
/* ====================================================================== */

typedef enum {
    FN_SQRT,
    FN_CBRT,
    FN_ROOT,
    FN_SQR,
    FN_CUBE,
    FN_LN,
    FN_LOG,
    FN_LOGB,
    FN_EXP,
    FN_SIN,
    FN_COS,
    FN_TAN,
    FN_ASIN,
    FN_ACOS,
    FN_ATAN,
    FN_SINH,
    FN_COSH,
    FN_TANH,
    FN_FACT,
    FN_NPR,
    FN_NCR,
    FN_ABS,
    FN_FLOOR,
    FN_CEIL,
    FN_ROUND,
    FN_HEX,
    FN_BIN,
    FN_OCT,
    FN_DEC
} FunctionId;

typedef struct {
    const char *name; /* lower-case canonical name; matching is case-insensitive */
    int arity;
    FunctionId id;
} FunctionDef;

static const FunctionDef FUNCTIONS[] = {
    { "sqrt",  1, FN_SQRT  },
    { "cbrt",  1, FN_CBRT  },
    { "root",  2, FN_ROOT  },
    { "sqr",   1, FN_SQR   },
    { "cube",  1, FN_CUBE  },
    { "ln",    1, FN_LN    },
    { "log",   1, FN_LOG   },
    { "logb",  2, FN_LOGB  },
    { "exp",   1, FN_EXP   },
    { "sin",   1, FN_SIN   },
    { "cos",   1, FN_COS   },
    { "tan",   1, FN_TAN   },
    { "asin",  1, FN_ASIN  },
    { "acos",  1, FN_ACOS  },
    { "atan",  1, FN_ATAN  },
    { "sinh",  1, FN_SINH  },
    { "cosh",  1, FN_COSH  },
    { "tanh",  1, FN_TANH  },
    { "fact",  1, FN_FACT  },
    { "npr",   2, FN_NPR   },
    { "ncr",   2, FN_NCR   },
    { "abs",   1, FN_ABS   },
    { "floor", 1, FN_FLOOR },
    { "ceil",  1, FN_CEIL  },
    { "round", 1, FN_ROUND },
    { "hex",   1, FN_HEX   },
    { "bin",   1, FN_BIN   },
    { "oct",   1, FN_OCT   },
    { "dec",   1, FN_DEC   }
};

#define FUNCTION_COUNT (sizeof(FUNCTIONS) / sizeof(FUNCTIONS[0]))

typedef struct {
    const TokenList *tokens;
    size_t index;
    AngleMode mode;
    double ans;
    double memory;
    NumberBase display_base;
    CalcError *err;
} ParseState;

/* Forward declarations for the mutually recursive grammar rules. */
static double parse_expression(ParseState *p);
static double parse_term(ParseState *p);
static double parse_unary(ParseState *p);
static double parse_power(ParseState *p);
static double parse_postfix(ParseState *p);
static double parse_primary(ParseState *p);

/* ====================================================================== */
/*  Small helpers                                                         */
/* ====================================================================== */

static bool has_error(const ParseState *p)
{
    return p->err->code != CALC_OK;
}

static bool equal_ci(const char *a, const char *b)
{
    while (*a != '\0' && *b != '\0') {
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b)) {
            return false;
        }
        a++;
        b++;
    }
    return *a == '\0' && *b == '\0';
}

static const FunctionDef *find_function(const char *name)
{
    size_t i;

    for (i = 0; i < FUNCTION_COUNT; i++) {
        if (equal_ci(name, FUNCTIONS[i].name)) {
            return &FUNCTIONS[i];
        }
    }
    return NULL;
}

static const Token *peek_token(const ParseState *p)
{
    return &p->tokens->items[p->index];
}

/* Return the current token and move forward, stopping safely at TOK_END. */
static const Token *advance_token(ParseState *p)
{
    const Token *token = &p->tokens->items[p->index];

    if (p->index + 1 < p->tokens->count) {
        p->index++;
    }
    return token;
}

static void format_token_label(const Token *token, char *buffer, size_t size)
{
    if (token->type == TOK_IDENT) {
        snprintf(buffer, size, "'%s'", token->text);
    } else {
        snprintf(buffer, size, "%s", lexer_token_name(token->type));
    }
}

static double fail_at_token(ParseState *p, const Token *token,
                            const char *problem)
{
    char label[64];
    char message[256];

    format_token_label(token, label, sizeof(label));
    snprintf(message, sizeof(message),
             "Syntax error at position %zu: %s %s",
             token->pos + 1, problem, label);
    calc_error_set(p->err, CALC_ERR_SYNTAX, message);
    return NAN;
}

static bool token_starts_value(const Token *token)
{
    return token->type == TOK_NUMBER || token->type == TOK_IDENT ||
           token->type == TOK_LPAREN;
}

/* ====================================================================== */
/*  Function dispatch                                                     */
/* ====================================================================== */

/*
 * hex()/bin()/oct() are identity functions on their numeric value; their
 * real effect is to request a display base for the final result.  They only
 * accept exactly representable integers up to 2^53.
 */
static double set_base_result(ParseState *p, NumberBase base, double value)
{
    if (!math_is_integer(value)) {
        calc_error_set(p->err, CALC_ERR_DOMAIN,
                       "Domain error: hex()/bin()/oct() require an integer argument");
        return NAN;
    }
    if (fabs(value) > CALC_MAX_BASE_INTEGER) {
        calc_error_set(p->err, CALC_ERR_DOMAIN,
                       "Domain error: base conversion supports integers up to 2^53");
        return NAN;
    }
    p->display_base = base;
    return value;
}

static double apply_function(ParseState *p, const FunctionDef *fn,
                             const double args[2])
{
    switch (fn->id) {
    case FN_SQRT:  return math_sqrt(args[0], p->err);
    case FN_CBRT:  return math_cbrt(args[0], p->err);
    case FN_ROOT:  return math_root(args[0], args[1], p->err);
    case FN_SQR:   return math_sqr(args[0], p->err);
    case FN_CUBE:  return math_cube(args[0], p->err);
    case FN_LN:    return math_ln(args[0], p->err);
    case FN_LOG:   return math_log10(args[0], p->err);
    case FN_LOGB:  return math_log_base(args[0], args[1], p->err);
    case FN_EXP:   return math_exp(args[0], p->err);
    case FN_SIN:   return math_sin(args[0], p->mode, p->err);
    case FN_COS:   return math_cos(args[0], p->mode, p->err);
    case FN_TAN:   return math_tan(args[0], p->mode, p->err);
    case FN_ASIN:  return math_asin(args[0], p->mode, p->err);
    case FN_ACOS:  return math_acos(args[0], p->mode, p->err);
    case FN_ATAN:  return math_atan(args[0], p->mode, p->err);
    case FN_SINH:  return math_sinh(args[0], p->err);
    case FN_COSH:  return math_cosh(args[0], p->err);
    case FN_TANH:  return math_tanh(args[0], p->err);
    case FN_FACT:  return math_factorial(args[0], p->err);
    case FN_NPR:   return math_npr(args[0], args[1], p->err);
    case FN_NCR:   return math_ncr(args[0], args[1], p->err);
    case FN_ABS:   return math_abs(args[0]);
    case FN_FLOOR: return math_floor(args[0]);
    case FN_CEIL:  return math_ceil(args[0]);
    case FN_ROUND: return math_round(args[0]);
    case FN_HEX:   return set_base_result(p, BASE_HEX, args[0]);
    case FN_BIN:   return set_base_result(p, BASE_BIN, args[0]);
    case FN_OCT:   return set_base_result(p, BASE_OCT, args[0]);
    case FN_DEC:
        p->display_base = BASE_DEC;
        return args[0];
    }
    return NAN; /* unreachable for valid FunctionId values */
}

/*
 * Parse the argument list of a function call.  The opening '(' is still the
 * current token when this is called.  Generic argument collection lets us
 * report exact arity errors such as "sin() expects 1 argument, got 0".
 */
static double parse_function_call(ParseState *p, const FunctionDef *fn,
                                  const Token *name_token)
{
    const Token *lparen = advance_token(p);
    size_t open_pos = lparen->pos;
    double args[2] = { 0.0, 0.0 };
    int argc = 0;

    if (peek_token(p)->type == TOK_RPAREN) {
        advance_token(p);
    } else {
        for (;;) {
            double value = parse_expression(p);
            if (has_error(p)) {
                return NAN;
            }
            if (argc < 2) {
                args[argc] = value;
            }
            argc++;

            if (peek_token(p)->type == TOK_COMMA) {
                advance_token(p);
                continue;
            }
            break;
        }

        if (peek_token(p)->type != TOK_RPAREN) {
            const Token *current = peek_token(p);
            char message[256];

            if (fn->arity == 2 && argc == 1 && token_starts_value(current)) {
                snprintf(message, sizeof(message),
                         "Syntax error at position %zu: expected ',' or ')' in call to '%s'",
                         current->pos + 1, name_token->text);
            } else {
                snprintf(message, sizeof(message),
                         "Syntax error at position %zu: missing ')' for '(' at position %zu",
                         current->pos + 1, open_pos + 1);
            }
            calc_error_set(p->err, CALC_ERR_SYNTAX, message);
            return NAN;
        }
        advance_token(p);
    }

    if (argc != fn->arity) {
        char message[192];
        snprintf(message, sizeof(message),
                 "Syntax error: function '%s' expects %d argument%s, but received %d",
                 name_token->text, fn->arity, (fn->arity == 1) ? "" : "s",
                 argc);
        calc_error_set(p->err, CALC_ERR_SYNTAX, message);
        return NAN;
    }

    return apply_function(p, fn, args);
}

/* ====================================================================== */
/*  Grammar rules                                                         */
/* ====================================================================== */

static double parse_primary(ParseState *p)
{
    const Token *token = peek_token(p);

    if (token->type == TOK_NUMBER) {
        advance_token(p);
        return token->number;
    }

    if (token->type == TOK_IDENT) {
        const FunctionDef *fn;

        advance_token(p);
        fn = find_function(token->text);
        if (fn != NULL) {
            if (peek_token(p)->type != TOK_LPAREN) {
                char message[192];
                snprintf(message, sizeof(message),
                         "Syntax error at position %zu: expected '(' after function '%s'",
                         token->pos + 1, token->text);
                calc_error_set(p->err, CALC_ERR_SYNTAX, message);
                return NAN;
            }
            return parse_function_call(p, fn, token);
        }

        /* Named constants and variables (case-insensitive). */
        if (equal_ci(token->text, "pi")) {
            return CALC_PI;
        }
        if (equal_ci(token->text, "e")) {
            return CALC_E;
        }
        if (equal_ci(token->text, "ans")) {
            return p->ans;
        }
        if (equal_ci(token->text, "mr")) {
            return p->memory;
        }

        {
            char message[192];
            if (peek_token(p)->type == TOK_LPAREN) {
                snprintf(message, sizeof(message),
                         "Syntax error at position %zu: unknown function '%s'",
                         token->pos + 1, token->text);
            } else {
                snprintf(message, sizeof(message),
                         "Syntax error at position %zu: unknown identifier '%s'",
                         token->pos + 1, token->text);
            }
            calc_error_set(p->err, CALC_ERR_SYNTAX, message);
            return NAN;
        }
    }

    if (token->type == TOK_LPAREN) {
        size_t open_pos = token->pos;
        double value;

        advance_token(p);
        value = parse_expression(p);
        if (has_error(p)) {
            return NAN;
        }
        if (peek_token(p)->type != TOK_RPAREN) {
            const Token *current = peek_token(p);
            char message[256];
            snprintf(message, sizeof(message),
                     "Syntax error at position %zu: missing ')' for '(' at position %zu",
                     current->pos + 1, open_pos + 1);
            calc_error_set(p->err, CALC_ERR_SYNTAX, message);
            return NAN;
        }
        advance_token(p);
        return value;
    }

    if (token->type == TOK_END) {
        char message[160];
        snprintf(message, sizeof(message),
                 "Syntax error at position %zu: expected an operand but reached the end of the expression",
                 token->pos + 1);
        calc_error_set(p->err, CALC_ERR_SYNTAX, message);
        return NAN;
    }

    return fail_at_token(p, token, "expected an operand, found");
}

static double parse_postfix(ParseState *p)
{
    double value = parse_primary(p);

    if (has_error(p)) {
        return NAN;
    }

    /* Postfix factorial binds more tightly than '^' and unary minus. */
    while (peek_token(p)->type == TOK_BANG) {
        advance_token(p);
        value = math_factorial(value, p->err);
        if (has_error(p)) {
            return NAN;
        }
    }
    return value;
}

static double parse_power(ParseState *p)
{
    double base = parse_postfix(p);
    double exponent;

    if (has_error(p)) {
        return NAN;
    }
    if (peek_token(p)->type != TOK_CARET) {
        return base;
    }

    advance_token(p);

    /*
     * The right-hand side is parsed as unary -> power, which gives:
     *   - right associativity: 2^3^2 = 2^(3^2) = 512
     *   - signed exponents:    2^-3 = 0.125
     * Because unary minus is below power, -2^2 = -(2^2) = -4.
     */
    exponent = parse_unary(p);
    if (has_error(p)) {
        return NAN;
    }
    return math_pow(base, exponent, p->err);
}

static double parse_unary(ParseState *p)
{
    const Token *token = peek_token(p);

    if (token->type == TOK_PLUS) {
        advance_token(p);
        return parse_unary(p);
    }
    if (token->type == TOK_MINUS) {
        double value;

        advance_token(p);
        value = parse_unary(p);
        if (has_error(p)) {
            return NAN;
        }
        return math_neg(value);
    }
    return parse_power(p);
}

static double parse_term(ParseState *p)
{
    double value = parse_unary(p);

    if (has_error(p)) {
        return NAN;
    }

    for (;;) {
        const Token *token = peek_token(p);
        double rhs;

        if (token->type == TOK_STAR) {
            advance_token(p);
            rhs = parse_unary(p);
            if (has_error(p)) {
                return NAN;
            }
            value = math_mul(value, rhs, p->err);
        } else if (token->type == TOK_SLASH) {
            advance_token(p);
            rhs = parse_unary(p);
            if (has_error(p)) {
                return NAN;
            }
            value = math_div(value, rhs, p->err);
        } else if (token->type == TOK_PERCENT) {
            advance_token(p);
            rhs = parse_unary(p);
            if (has_error(p)) {
                return NAN;
            }
            value = math_mod(value, rhs, p->err);
        } else if (token->type == TOK_IDENT || token->type == TOK_LPAREN) {
            /*
             * Implicit multiplication: 2pi, 3(4+5), 2sin(30),
             * (1+2)(3+4), 2sqrt(9), 2Ans, 2MR.  A following number is not
             * accepted here, so "2 3" is properly reported as a syntax error.
             */
            rhs = parse_unary(p);
            if (has_error(p)) {
                return NAN;
            }
            value = math_mul(value, rhs, p->err);
        } else {
            break;
        }

        if (has_error(p)) {
            return NAN;
        }
    }
    return value;
}

static double parse_expression(ParseState *p)
{
    double value = parse_term(p);

    if (has_error(p)) {
        return NAN;
    }

    while (peek_token(p)->type == TOK_PLUS ||
           peek_token(p)->type == TOK_MINUS) {
        TokenType operation = peek_token(p)->type;
        double rhs;

        advance_token(p);
        rhs = parse_term(p);
        if (has_error(p)) {
            return NAN;
        }
        if (operation == TOK_PLUS) {
            value = math_add(value, rhs, p->err);
        } else {
            value = math_sub(value, rhs, p->err);
        }
        if (has_error(p)) {
            return NAN;
        }
    }
    return value;
}

/* ====================================================================== */
/*  Public entry point                                                    */
/* ====================================================================== */

bool parser_eval(const char *expression, AngleMode mode, double ans,
                 double memory, EvalResult *result, CalcError *err)
{
    TokenList tokens;
    ParseState state;
    double value;

    if (err == NULL || result == NULL || expression == NULL) {
        if (err != NULL) {
            calc_error_set(err, CALC_ERR_SYNTAX,
                           "Internal error: invalid parser arguments");
        }
        return false;
    }

    calc_error_clear(err);
    result->value = NAN;
    result->display_base = BASE_DEC;

    if (!lexer_tokenize(expression, &tokens, err)) {
        return false;
    }

    state.tokens = &tokens;
    state.index = 0;
    state.mode = mode;
    state.ans = ans;
    state.memory = memory;
    state.display_base = BASE_DEC;
    state.err = err;

    value = parse_expression(&state);
    if (has_error(&state)) {
        return false;
    }

    /* Anything left after a complete expression is a syntax error. */
    if (peek_token(&state)->type != TOK_END) {
        const Token *extra = peek_token(&state);
        char label[64];
        char message[256];

        format_token_label(extra, label, sizeof(label));
        if (extra->type == TOK_RPAREN) {
            snprintf(message, sizeof(message),
                     "Syntax error at position %zu: unmatched ')'",
                     extra->pos + 1);
        } else if (token_starts_value(extra)) {
            snprintf(message, sizeof(message),
                     "Syntax error at position %zu: unexpected %s (missing operator?)",
                     extra->pos + 1, label);
        } else {
            snprintf(message, sizeof(message),
                     "Syntax error at position %zu: unexpected %s",
                     extra->pos + 1, label);
        }
        calc_error_set(err, CALC_ERR_SYNTAX, message);
        return false;
    }

    /* Final safety net: no non-finite value may ever escape the evaluator. */
    if (!isfinite(value)) {
        if (isnan(value)) {
            calc_error_set(err, CALC_ERR_DOMAIN,
                           "Domain error: result is not a real number");
        } else {
            calc_error_set(err, CALC_ERR_OVERFLOW,
                           "Overflow: result is too large");
        }
        return false;
    }

    result->value = value;
    result->display_base = state.display_base;
    return true;
}
