#ifndef PARSER_H
#define PARSER_H

#include <stdbool.h>

#include "math_ops.h"

typedef struct {
    double value;
    NumberBase display_base; /* base requested by hex()/bin()/oct()/dec() */
} EvalResult;

/*
 * Evaluate a complete mathematical expression using a recursive-descent
 * parser (see parser.c for the grammar).  The function never calls exit();
 * failures are reported through err and the return value is false.
 *
 * Parameters:
 *   expression - NUL-terminated input text
 *   mode       - current angle mode (DEG or RAD)
 *   ans        - value of the Ans variable
 *   memory     - value recalled by MR
 */
bool parser_eval(const char *expression, AngleMode mode, double ans,
                 double memory, EvalResult *result, CalcError *err);

#endif /* PARSER_H */
