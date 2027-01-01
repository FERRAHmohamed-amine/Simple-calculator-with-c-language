#include "math_ops.h"

#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

/* ====================================================================== */
/*  Error helpers                                                         */
/* ====================================================================== */

void calc_error_clear(CalcError *err)
{
    if (err == NULL) {
        return;
    }
    err->code = CALC_OK;
    err->message[0] = '\0';
}

void calc_error_set(CalcError *err, CalcErrorCode code, const char *message)
{
    size_t i;

    if (err == NULL) {
        return;
    }

    err->code = code;

    if (message == NULL) {
        err->message[0] = '\0';
        return;
    }

    /* Bounded copy: keeps the error module free of non-standard strlcpy. */
    i = 0;
    while (i + 1 < sizeof(err->message) && message[i] != '\0') {
        err->message[i] = message[i];
        i++;
    }
    err->message[i] = '\0';
}

bool calc_error_ok(const CalcError *err)
{
    return err != NULL && err->code == CALC_OK;
}

static double fail(CalcError *err, CalcErrorCode code, const char *message)
{
    calc_error_set(err, code, message);
    return NAN;
}

/*
 * Inspect a result produced by ordinary arithmetic.
 * NaN means a domain problem; infinity means the value left the double range.
 */
static double check_result(double result, const char *domain_msg,
                           const char *overflow_msg, CalcError *err)
{
    if (isnan(result)) {
        return fail(err, CALC_ERR_DOMAIN, domain_msg);
    }
    if (isinf(result)) {
        return fail(err, CALC_ERR_OVERFLOW, overflow_msg);
    }
    return result;
}

/*
 * Inspect a result produced by a libm function.  Besides isnan()/isinf(),
 * errno == ERANGE is honoured so overflow reported by libm is never ignored.
 * (Underflow to zero also sets ERANGE on some systems; that is accepted as 0.)
 */
static double check_libm(double result, int saved_errno,
                         const char *domain_msg, const char *overflow_msg,
                         CalcError *err)
{
    if (isnan(result)) {
        return fail(err, CALC_ERR_DOMAIN, domain_msg);
    }
    if (isinf(result) ||
        (saved_errno == ERANGE && isfinite(result) && fabs(result) > 1.0)) {
        return fail(err, CALC_ERR_OVERFLOW, overflow_msg);
    }
    return result;
}

/* ====================================================================== */
/*  Mode and display formatting                                           */
/* ====================================================================== */

const char *angle_mode_name(AngleMode mode)
{
    return (mode == ANGLE_RAD) ? "RAD" : "DEG";
}

bool math_format_number(double value, NumberBase base, char *buffer,
                        size_t buffer_size, CalcError *err)
{
    static const char DIGITS[] = "0123456789ABCDEF";
    const char *prefix;
    unsigned int radix;
    unsigned long long magnitude;
    char reversed[80];
    char output[96];
    size_t reversed_len = 0;
    size_t output_len = 0;
    bool negative;
    int written;

    if (buffer == NULL || buffer_size == 0) {
        calc_error_set(err, CALC_ERR_DOMAIN,
                       "Internal error: invalid output buffer");
        return false;
    }

    if (!isfinite(value)) {
        calc_error_set(err, CALC_ERR_OVERFLOW,
                       "Result is not a finite number and cannot be displayed");
        return false;
    }

    /* Normalise -0.0 so that it is displayed as "0", not "-0". */
    if (value == 0.0) {
        value = 0.0;
    }

    if (base == BASE_DEC) {
        written = snprintf(buffer, buffer_size, "%.10g", value);
        if (written < 0 || (size_t)written >= buffer_size) {
            calc_error_set(err, CALC_ERR_DOMAIN,
                           "Internal error: result formatting failed");
            return false;
        }
        return true;
    }

    if (base != BASE_HEX && base != BASE_BIN && base != BASE_OCT) {
        calc_error_set(err, CALC_ERR_DOMAIN, "Unknown number base");
        return false;
    }

    if (!math_is_integer(value)) {
        calc_error_set(err, CALC_ERR_DOMAIN,
                       "Domain error: base conversion requires an integer result");
        return false;
    }

    if (fabs(value) > CALC_MAX_BASE_INTEGER) {
        calc_error_set(err, CALC_ERR_DOMAIN,
                       "Domain error: base conversion supports integers up to 2^53");
        return false;
    }

    if (base == BASE_HEX) {
        radix = 16;
        prefix = "0x";
    } else if (base == BASE_BIN) {
        radix = 2;
        prefix = "0b";
    } else {
        radix = 8;
        prefix = "0o";
    }

    negative = value < 0.0;
    magnitude = (unsigned long long)fabs(value);

    do {
        reversed[reversed_len++] = DIGITS[magnitude % radix];
        magnitude /= radix;
    } while (magnitude > 0);

    if (negative) {
        output[output_len++] = '-';
    }
    output[output_len++] = prefix[0];
    output[output_len++] = prefix[1];
    while (reversed_len > 0) {
        output[output_len++] = reversed[--reversed_len];
    }
    output[output_len] = '\0';

    if (output_len + 1 > buffer_size) {
        calc_error_set(err, CALC_ERR_DOMAIN,
                       "Internal error: formatted result does not fit in buffer");
        return false;
    }

    memcpy(buffer, output, output_len + 1);
    return true;
}

/* ====================================================================== */
/*  Basic arithmetic                                                      */
/* ====================================================================== */

double math_add(double a, double b, CalcError *err)
{
    return check_result(a + b,
                        "Domain error: addition produced an invalid result",
                        "Overflow: addition result is too large", err);
}

double math_sub(double a, double b, CalcError *err)
{
    return check_result(a - b,
                        "Domain error: subtraction produced an invalid result",
                        "Overflow: subtraction result is too large", err);
}

double math_mul(double a, double b, CalcError *err)
{
    return check_result(a * b,
                        "Domain error: multiplication produced an invalid result",
                        "Overflow: multiplication result is too large", err);
}

double math_div(double a, double b, CalcError *err)
{
    if (b == 0.0) {
        return fail(err, CALC_ERR_DIV_ZERO, "Division by zero");
    }
    return check_result(a / b,
                        "Domain error: division produced an invalid result",
                        "Overflow: division result is too large", err);
}

double math_mod(double a, double b, CalcError *err)
{
    if (b == 0.0) {
        return fail(err, CALC_ERR_DIV_ZERO, "Modulo by zero");
    }
    return check_result(fmod(a, b),
                        "Domain error: modulo produced an invalid result",
                        "Overflow: modulo result is too large", err);
}

double math_neg(double a)
{
    return -a;
}

/*
 * Power operator.  Cases that C's pow() alone would silently turn into NaN or
 * infinity are classified explicitly so the user gets an accurate diagnosis.
 */
double math_pow(double a, double b, CalcError *err)
{
    double result;
    int saved_errno;

    if (a == 0.0) {
        if (b == 0.0) {
            return fail(err, CALC_ERR_DOMAIN, "Domain error: 0^0 is undefined");
        }
        if (b < 0.0) {
            return fail(err, CALC_ERR_DIV_ZERO,
                        "Division by zero: zero cannot be raised to a negative power");
        }
    }

    /* Non-integer exponents of a negative base have no real result. */
    if (a < 0.0 && !math_is_integer(b)) {
        return fail(err, CALC_ERR_DOMAIN,
                    "Domain error: negative base with a non-integer exponent");
    }

    errno = 0;
    result = pow(a, b);
    saved_errno = errno;

    return check_libm(result, saved_errno,
                      "Domain error: power result is not a real number",
                      "Overflow: power result is too large", err);
}

/* ====================================================================== */
/*  Powers and roots                                                      */
/* ====================================================================== */

double math_sqrt(double x, CalcError *err)
{
    double result;
    int saved_errno;

    if (x < 0.0) {
        return fail(err, CALC_ERR_DOMAIN,
                    "Domain error: sqrt() is undefined for negative numbers");
    }

    errno = 0;
    result = sqrt(x);
    saved_errno = errno;
    return check_libm(result, saved_errno,
                      "Domain error: sqrt() received an invalid argument",
                      "Overflow: sqrt() result is too large", err);
}

double math_cbrt(double x, CalcError *err)
{
    double result;
    int saved_errno;

    if (!isfinite(x)) {
        return fail(err, CALC_ERR_DOMAIN,
                    "Domain error: cbrt() requires a finite argument");
    }

    errno = 0;
    result = cbrt(x);
    saved_errno = errno;
    return check_libm(result, saved_errno,
                      "Domain error: cbrt() received an invalid argument",
                      "Overflow: cbrt() result is too large", err);
}

/*
 * root(n, x) = the n-th root of x.
 * The index n must be a positive integer.  Odd roots of negative numbers are
 * real (e.g. root(3, -8) = -2); even roots of negative numbers are a domain
 * error.
 */
double math_root(double n, double x, CalcError *err)
{
    double result;
    int saved_errno;

    if (!math_is_integer(n) || n <= 0.0) {
        return fail(err, CALC_ERR_DOMAIN,
                    "Domain error: root() index must be a positive integer");
    }

    if (n == 2.0) {
        if (x < 0.0) {
            return fail(err, CALC_ERR_DOMAIN,
                        "Domain error: root() with even index is undefined for negative numbers");
        }
        return math_sqrt(x, err);
    }
    if (n == 3.0) {
        return math_cbrt(x, err);
    }
    if (x == 0.0) {
        return 0.0;
    }

    if (x < 0.0) {
        if (fmod(n, 2.0) == 0.0) {
            return fail(err, CALC_ERR_DOMAIN,
                        "Domain error: root() with even index is undefined for negative numbers");
        }
        errno = 0;
        result = -pow(-x, 1.0 / n);
        saved_errno = errno;
        return check_libm(result, saved_errno,
                          "Domain error: root() result is not a real number",
                          "Overflow: root() result is too large", err);
    }

    errno = 0;
    result = pow(x, 1.0 / n);
    saved_errno = errno;
    return check_libm(result, saved_errno,
                      "Domain error: root() result is not a real number",
                      "Overflow: root() result is too large", err);
}

double math_sqr(double x, CalcError *err)
{
    return check_result(x * x,
                        "Domain error: sqr() produced an invalid result",
                        "Overflow: sqr() result is too large", err);
}

double math_cube(double x, CalcError *err)
{
    return check_result(x * x * x,
                        "Domain error: cube() produced an invalid result",
                        "Overflow: cube() result is too large", err);
}

/* ====================================================================== */
/*  Logarithms and exponentials                                           */
/* ====================================================================== */

double math_ln(double x, CalcError *err)
{
    double result;
    int saved_errno;

    if (x <= 0.0) {
        return fail(err, CALC_ERR_DOMAIN,
                    "Domain error: ln() requires a positive argument");
    }

    errno = 0;
    result = log(x);
    saved_errno = errno;
    return check_libm(result, saved_errno,
                      "Domain error: ln() received an invalid argument",
                      "Overflow: ln() result is too large", err);
}

double math_log10(double x, CalcError *err)
{
    double result;
    int saved_errno;

    if (x <= 0.0) {
        return fail(err, CALC_ERR_DOMAIN,
                    "Domain error: log() requires a positive argument");
    }

    errno = 0;
    result = log10(x);
    saved_errno = errno;
    return check_libm(result, saved_errno,
                      "Domain error: log() received an invalid argument",
                      "Overflow: log() result is too large", err);
}

double math_log_base(double base, double x, CalcError *err)
{
    double result;
    int saved_errno;

    if (base <= 0.0 || base == 1.0) {
        return fail(err, CALC_ERR_DOMAIN,
                    "Domain error: logb() base must be positive and not equal to 1");
    }
    if (x <= 0.0) {
        return fail(err, CALC_ERR_DOMAIN,
                    "Domain error: logb() requires a positive argument");
    }
    if (base == 10.0) {
        return math_log10(x, err);
    }

    errno = 0;
    result = log(x) / log(base);
    saved_errno = errno;
    return check_libm(result, saved_errno,
                      "Domain error: logb() received an invalid argument",
                      "Overflow: logb() result is too large", err);
}

double math_exp(double x, CalcError *err)
{
    double result;
    int saved_errno;

    if (!isfinite(x)) {
        return fail(err, CALC_ERR_DOMAIN,
                    "Domain error: exp() requires a finite argument");
    }

    errno = 0;
    result = exp(x);
    saved_errno = errno;
    return check_libm(result, saved_errno,
                      "Domain error: exp() received an invalid argument",
                      "Overflow: exp() result is too large", err);
}

/* ====================================================================== */
/*  Trigonometry                                                          */
/* ====================================================================== */

/*
 * Exact zeros of sin/cos/tan can come back from libm as tiny residues, e.g.
 * sin(pi) = 1.2246e-16 or cos(90 deg) = 6.1232e-17.  Casio-style calculators
 * report these as 0.
 *
 * We snap a result to zero only when the angle is also within rounding
 * distance of a true zero of the function (offset + k*pi).  This avoids
 * erasing legitimately small answers such as sin(1e-13).
 *
 *   reduced_angle - angle used to evaluate the function (radians)
 *   zero_offset   - 0 for sin/tan, pi/2 for cos
 *   scale_angle   - original angle in radians, used to scale the tolerance
 */
static double snap_zero_near_angle(double result, double reduced_angle,
                                   double zero_offset, double scale_angle)
{
    double tolerance = 1e-15 * fmax(1.0, fabs(scale_angle));
    double shifted;
    double distance;

    if (tolerance > 1e-9) {
        tolerance = 1e-9;
    }

    shifted = fmod(reduced_angle - zero_offset, CALC_PI);
    distance = fabs(shifted);
    if (distance > CALC_PI / 2.0) {
        distance = CALC_PI - distance;
    }

    return (distance < tolerance) ? 0.0 : result;
}

double math_sin(double x, AngleMode mode, CalcError *err)
{
    double result;
    double reduced;
    double scale_angle;
    int saved_errno;

    if (!isfinite(x)) {
        return fail(err, CALC_ERR_DOMAIN,
                    "Domain error: sin() requires a finite argument");
    }

    errno = 0;
    if (mode == ANGLE_DEG) {
        reduced = fmod(x, 360.0) * (CALC_PI / 180.0);
        scale_angle = x * (CALC_PI / 180.0);
        result = sin(reduced);
    } else {
        reduced = x;
        scale_angle = x;
        result = sin(x);
    }
    saved_errno = errno;
    result = check_libm(result, saved_errno,
                        "Domain error: sin() received an invalid argument",
                        "Overflow: sin() result is too large", err);
    if (isnan(result)) {
        return result;
    }
    return snap_zero_near_angle(result, reduced, 0.0, scale_angle);
}

double math_cos(double x, AngleMode mode, CalcError *err)
{
    double result;
    double reduced;
    double scale_angle;
    int saved_errno;

    if (!isfinite(x)) {
        return fail(err, CALC_ERR_DOMAIN,
                    "Domain error: cos() requires a finite argument");
    }

    errno = 0;
    if (mode == ANGLE_DEG) {
        reduced = fmod(x, 360.0) * (CALC_PI / 180.0);
        scale_angle = x * (CALC_PI / 180.0);
        result = cos(reduced);
    } else {
        reduced = x;
        scale_angle = x;
        result = cos(x);
    }
    saved_errno = errno;
    result = check_libm(result, saved_errno,
                        "Domain error: cos() received an invalid argument",
                        "Overflow: cos() result is too large", err);
    if (isnan(result)) {
        return result;
    }
    return snap_zero_near_angle(result, reduced, CALC_PI / 2.0, scale_angle);
}

double math_tan(double x, AngleMode mode, CalcError *err)
{
    double result;
    double reduced;
    double scale_angle;
    int saved_errno;

    if (!isfinite(x)) {
        return fail(err, CALC_ERR_DOMAIN,
                    "Domain error: tan() requires a finite argument");
    }

    errno = 0;
    if (mode == ANGLE_DEG) {
        double reduced_deg = fmod(x, 180.0);
        if (reduced_deg < 0.0) {
            reduced_deg += 180.0;
        }
        if (fabs(reduced_deg - 90.0) < 1e-12) {
            return fail(err, CALC_ERR_DOMAIN,
                        "Domain error: tan() is undefined at 90 + k*180 degrees");
        }
        reduced = reduced_deg * (CALC_PI / 180.0);
        scale_angle = x * (CALC_PI / 180.0);
        result = tan(reduced);
    } else {
        reduced = x;
        scale_angle = x;
        result = tan(x);
    }
    saved_errno = errno;
    result = check_libm(result, saved_errno,
                        "Domain error: tan() received an invalid argument",
                        "Overflow: tan() result is too large", err);
    if (isnan(result)) {
        return result;
    }
    return snap_zero_near_angle(result, reduced, 0.0, scale_angle);
}

/* Convert an inverse-trig result from radians if the calculator is in DEG. */
static double inverse_finish(double result, int saved_errno, AngleMode mode,
                             const char *name, CalcError *err)
{
    char domain_msg[96];

    if (isnan(result)) {
        snprintf(domain_msg, sizeof(domain_msg),
                 "Domain error: %s() received an invalid argument", name);
        return fail(err, CALC_ERR_DOMAIN, domain_msg);
    }
    if (isinf(result) ||
        (saved_errno == ERANGE && isfinite(result) && fabs(result) > 1.0)) {
        return fail(err, CALC_ERR_OVERFLOW,
                    "Overflow: inverse trigonometric result is too large");
    }

    if (mode == ANGLE_DEG) {
        result *= 180.0 / CALC_PI;
    }
    return result;
}

double math_asin(double x, AngleMode mode, CalcError *err)
{
    if (x < -1.0 || x > 1.0) {
        return fail(err, CALC_ERR_DOMAIN,
                    "Domain error: asin() requires an argument in [-1, 1]");
    }
    errno = 0;
    {
        double result = asin(x);
        int saved_errno = errno;
        return inverse_finish(result, saved_errno, mode, "asin", err);
    }
}

double math_acos(double x, AngleMode mode, CalcError *err)
{
    if (x < -1.0 || x > 1.0) {
        return fail(err, CALC_ERR_DOMAIN,
                    "Domain error: acos() requires an argument in [-1, 1]");
    }
    errno = 0;
    {
        double result = acos(x);
        int saved_errno = errno;
        return inverse_finish(result, saved_errno, mode, "acos", err);
    }
}

double math_atan(double x, AngleMode mode, CalcError *err)
{
    errno = 0;
    {
        double result = atan(x);
        int saved_errno = errno;
        return inverse_finish(result, saved_errno, mode, "atan", err);
    }
}

/* ====================================================================== */
/*  Hyperbolic functions (never affected by DEG/RAD mode)                 */
/* ====================================================================== */

double math_sinh(double x, CalcError *err)
{
    double result;
    int saved_errno;

    if (!isfinite(x)) {
        return fail(err, CALC_ERR_DOMAIN,
                    "Domain error: sinh() requires a finite argument");
    }
    errno = 0;
    result = sinh(x);
    saved_errno = errno;
    return check_libm(result, saved_errno,
                      "Domain error: sinh() received an invalid argument",
                      "Overflow: sinh() result is too large", err);
}

double math_cosh(double x, CalcError *err)
{
    double result;
    int saved_errno;

    if (!isfinite(x)) {
        return fail(err, CALC_ERR_DOMAIN,
                    "Domain error: cosh() requires a finite argument");
    }
    errno = 0;
    result = cosh(x);
    saved_errno = errno;
    return check_libm(result, saved_errno,
                      "Domain error: cosh() received an invalid argument",
                      "Overflow: cosh() result is too large", err);
}

double math_tanh(double x, CalcError *err)
{
    double result;
    int saved_errno;

    if (!isfinite(x)) {
        return fail(err, CALC_ERR_DOMAIN,
                    "Domain error: tanh() requires a finite argument");
    }
    errno = 0;
    result = tanh(x);
    saved_errno = errno;
    return check_libm(result, saved_errno,
                      "Domain error: tanh() received an invalid argument",
                      "Overflow: tanh() result is too large", err);
}

/* ====================================================================== */
/*  Combinatorics                                                         */
/* ====================================================================== */

bool math_is_integer(double x)
{
    return isfinite(x) && floor(x) == x;
}

/*
 * Factorial is defined here for non-negative integers only.
 * 170! is the largest factorial that fits in an IEEE-754 double.
 */
double math_factorial(double x, CalcError *err)
{
    int n;
    int i;
    double result = 1.0;

    if (!isfinite(x)) {
        return fail(err, CALC_ERR_DOMAIN,
                    "Domain error: factorial requires a finite non-negative integer");
    }
    if (x < 0.0) {
        return fail(err, CALC_ERR_DOMAIN,
                    "Domain error: factorial is undefined for negative numbers");
    }
    if (!math_is_integer(x)) {
        return fail(err, CALC_ERR_DOMAIN,
                    "Domain error: factorial requires a non-negative integer");
    }
    if (x > 170.0) {
        return fail(err, CALC_ERR_OVERFLOW,
                    "Overflow: factorial is too large (170! is the maximum)");
    }

    n = (int)x;
    for (i = 2; i <= n; i++) {
        result *= (double)i;
        if (isinf(result)) {
            return fail(err, CALC_ERR_OVERFLOW,
                        "Overflow: factorial is too large (170! is the maximum)");
        }
    }
    return result;
}

static bool validate_comb_args(double n, double r, const char *invalid_msg,
                               const char *order_msg, CalcError *err)
{
    const double MAX_ARG = 1000000000.0; /* 1e9: keeps loops bounded and exact */

    if (!math_is_integer(n) || !math_is_integer(r) ||
        n < 0.0 || r < 0.0 || n > MAX_ARG || r > MAX_ARG) {
        calc_error_set(err, CALC_ERR_DOMAIN, invalid_msg);
        return false;
    }
    if (r > n) {
        calc_error_set(err, CALC_ERR_DOMAIN, order_msg);
        return false;
    }
    return true;
}

/* nPr(n, r) = n * (n-1) * ... * (n-r+1) */
double math_npr(double n, double r, CalcError *err)
{
    double result = 1.0;
    double i;

    if (!validate_comb_args(
            n, r,
            "Domain error: nPr() requires non-negative integer arguments (max 1e9)",
            "Domain error: nPr() requires r <= n", err)) {
        return NAN;
    }

    for (i = 0.0; i < r; i += 1.0) {
        result *= (n - i);
        if (isinf(result)) {
            return fail(err, CALC_ERR_OVERFLOW,
                        "Overflow: nPr() result is too large");
        }
    }
    return result;
}

/* nCr(n, r) = C(n, r), computed multiplicatively to limit overflow. */
double math_ncr(double n, double r, CalcError *err)
{
    double k;
    double i;
    double result = 1.0;

    if (!validate_comb_args(
            n, r,
            "Domain error: nCr() requires non-negative integer arguments (max 1e9)",
            "Domain error: nCr() requires r <= n", err)) {
        return NAN;
    }

    /* C(n, r) = C(n, n-r); use the smaller loop count. */
    k = (r < n - r) ? r : n - r;
    for (i = 1.0; i <= k; i += 1.0) {
        result *= (n - k + i) / i;
        if (isinf(result)) {
            return fail(err, CALC_ERR_OVERFLOW,
                        "Overflow: nCr() result is too large");
        }
    }
    return result;
}

/* ====================================================================== */
/*  Rounding / miscellaneous                                              */
/* ====================================================================== */

double math_abs(double x)
{
    return fabs(x);
}

double math_floor(double x)
{
    return floor(x);
}

double math_ceil(double x)
{
    return ceil(x);
}

double math_round(double x)
{
    return round(x);
}
