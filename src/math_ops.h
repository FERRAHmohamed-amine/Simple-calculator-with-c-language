#ifndef MATH_OPS_H
#define MATH_OPS_H

#include <stdbool.h>
#include <stddef.h>

/*
 * Mathematical constants (defined here instead of relying on non-standard
 * macros such as M_PI, which are not part of ISO C11).
 */
#define CALC_PI 3.14159265358979323846264338327950288
#define CALC_E  2.71828182845904523536028747135266250

/* Largest integer magnitude that a double can represent exactly. */
#define CALC_MAX_BASE_INTEGER 9007199254740992.0

typedef enum {
    ANGLE_DEG = 0,
    ANGLE_RAD = 1
} AngleMode;

typedef enum {
    BASE_DEC = 10,
    BASE_HEX = 16,
    BASE_BIN = 2,
    BASE_OCT = 8
} NumberBase;

typedef enum {
    CALC_OK = 0,
    CALC_ERR_SYNTAX,     /* malformed input or unknown name */
    CALC_ERR_DOMAIN,     /* mathematically undefined argument */
    CALC_ERR_DIV_ZERO,   /* division or modulo by zero */
    CALC_ERR_OVERFLOW    /* result is infinite / too large */
} CalcErrorCode;

typedef struct {
    CalcErrorCode code;
    char message[256];
} CalcError;

/* ---- Error object helpers ------------------------------------------- */

void calc_error_clear(CalcError *err);
void calc_error_set(CalcError *err, CalcErrorCode code, const char *message);
bool calc_error_ok(const CalcError *err);

/* ---- Mode / display helpers ----------------------------------------- */

const char *angle_mode_name(AngleMode mode);

/*
 * Format a finite double for display.  Decimal output uses up to 10
 * significant digits and trims trailing zeros (printf "%.10g").
 * HEX/BIN/OCT output requires an integer in [-2^53, 2^53].
 * Returns false and fills err on failure.
 */
bool math_format_number(double value, NumberBase base, char *buffer,
                        size_t buffer_size, CalcError *err);

/* ---- Basic arithmetic ------------------------------------------------ */

double math_add(double a, double b, CalcError *err);
double math_sub(double a, double b, CalcError *err);
double math_mul(double a, double b, CalcError *err);
double math_div(double a, double b, CalcError *err);
double math_mod(double a, double b, CalcError *err);
double math_pow(double a, double b, CalcError *err);
double math_neg(double a);

/* ---- Powers and roots ------------------------------------------------ */

double math_sqrt(double x, CalcError *err);
double math_cbrt(double x, CalcError *err);
double math_root(double n, double x, CalcError *err);
double math_sqr(double x, CalcError *err);
double math_cube(double x, CalcError *err);

/* ---- Logarithms and exponentials ------------------------------------ */

double math_ln(double x, CalcError *err);
double math_log10(double x, CalcError *err);
double math_log_base(double base, double x, CalcError *err);
double math_exp(double x, CalcError *err);

/* ---- Trigonometry (angle mode aware) --------------------------------- */

double math_sin(double x, AngleMode mode, CalcError *err);
double math_cos(double x, AngleMode mode, CalcError *err);
double math_tan(double x, AngleMode mode, CalcError *err);
double math_asin(double x, AngleMode mode, CalcError *err);
double math_acos(double x, AngleMode mode, CalcError *err);
double math_atan(double x, AngleMode mode, CalcError *err);

/* ---- Hyperbolic functions -------------------------------------------- */

double math_sinh(double x, CalcError *err);
double math_cosh(double x, CalcError *err);
double math_tanh(double x, CalcError *err);

/* ---- Combinatorics --------------------------------------------------- */

double math_factorial(double x, CalcError *err);
double math_npr(double n, double r, CalcError *err);
double math_ncr(double n, double r, CalcError *err);

/* ---- Rounding / misc ------------------------------------------------- */

bool math_is_integer(double x);
double math_abs(double x);
double math_floor(double x);
double math_ceil(double x);
double math_round(double x);

#endif /* MATH_OPS_H */
