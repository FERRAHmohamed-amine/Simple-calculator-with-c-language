#include <ctype.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "lexer.h"
#include "math_ops.h"
#include "memory.h"
#include "parser.h"

#define INPUT_BUFFER_SIZE (CALC_MAX_INPUT + 2)
#define FORMAT_BUFFER_SIZE 128

typedef enum {
    CMD_NOT_HANDLED,
    CMD_HANDLED,
    CMD_EXIT
} CommandResult;

/* ====================================================================== */
/*  String helpers                                                        */
/* ====================================================================== */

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

static void copy_text(char *destination, size_t destination_size,
                      const char *source)
{
    size_t i = 0;

    if (destination == NULL || destination_size == 0) {
        return;
    }
    if (source == NULL) {
        destination[0] = '\0';
        return;
    }
    while (i + 1 < destination_size && source[i] != '\0') {
        destination[i] = source[i];
        i++;
    }
    destination[i] = '\0';
}

/* Trim leading and trailing whitespace in place and return the new start. */
static char *trim_whitespace(char *text)
{
    char *start = text;
    char *end;

    while (*start != '\0' && isspace((unsigned char)*start)) {
        start++;
    }
    end = start + strlen(start);
    while (end > start && isspace((unsigned char)end[-1])) {
        end--;
    }
    *end = '\0';
    return start;
}

/* ====================================================================== */
/*  Banner and help                                                       */
/* ====================================================================== */

static void print_banner(AngleMode mode)
{
    printf("============================================================\n");
    printf("  SCIENTIFIC CALCULATOR  |  Casio-style C11 Edition\n");
    printf("============================================================\n");
    printf("  Angle mode : %s (%s)\n", angle_mode_name(mode),
           (mode == ANGLE_DEG) ? "degrees" : "radians");
    printf("  Precision  : up to 10 significant digits\n");
    printf("  Commands   : help, mode, deg, rad, history, clear, mc, mr, m+, m-, exit\n");
    printf("  Examples   : 2pi + 3(4+5)  |  ln(e^2) + sqrt(16) * sin(30) + 5!\n");
    printf("  Type help to see all commands, functions and syntax notes.\n");
    printf("------------------------------------------------------------\n");
}

static void print_help(void)
{
    puts("");
    puts("  COMMANDS");
    puts("    help             Show this reference");
    puts("    mode [deg|rad]   Toggle angle mode, or set it explicitly");
    puts("    deg / rad        Set angle mode to degrees / radians");
    puts("    history          Show the last 20 calculations");
    puts("    history clear    Clear the calculation history");
    puts("    clear            Clear the calculation history");
    puts("    mc               Clear memory (M = 0)");
    puts("    mr               Show memory value (inside expressions MR recalls it)");
    puts("    m+ [expr]        Add Ans (or expr) to memory");
    puts("    m- [expr]        Subtract Ans (or expr) from memory");
    puts("    exit / quit      Leave the calculator");
    puts("");
    puts("  OPERATORS (highest to lowest precedence)");
    puts("    ( )              Grouping and function calls");
    puts("    !                Postfix factorial, e.g. 5!");
    puts("    ^                Power, right-associative, e.g. 2^3^2 = 512");
    puts("    unary + -        e.g. -2^2 = -4, 2^-3 = 0.125");
    puts("    * / %            Multiply, divide, modulo");
    puts("    + -              Add, subtract");
    puts("    Implicit multiplication: 2pi, 3(4+5), 2sin(30), (1+2)(3+4)");
    puts("    It has the same precedence as * and / and is evaluated left to right.");
    puts("");
    puts("  FUNCTIONS (case-insensitive)");
    puts("    Powers/roots : sqrt(x) cbrt(x) root(n,x) sqr(x) cube(x)");
    puts("    Logs/exp     : ln(x) log(x) logb(base,x) exp(x)  (also 10^x, e^x)");
    puts("    Trig         : sin cos tan asin acos atan  (DEG or RAD mode)");
    puts("    Hyperbolic   : sinh cosh tanh");
    puts("    Combinatorics: fact(x) or x!, nPr(n,r), nCr(n,r)");
    puts("    Misc         : abs(x) floor(x) ceil(x) round(x)");
    puts("    Base convert : hex(x) bin(x) oct(x) dec(x)  (integer values)");
    puts("");
    puts("  CONSTANTS & VARIABLES");
    puts("    pi              3.141592653589793...");
    puts("    e               2.718281828459045...");
    puts("    Ans             Previous result");
    puts("    MR              Memory recall inside an expression, e.g. MR*2");
    puts("");
    puts("  EXAMPLES");
    puts("    ln(e^2) + sqrt(16) * sin(30) + 5!   -> 124 (in DEG mode)");
    puts("    3(4+5) + 2pi                        -> 33.28318531");
    puts("    nCr(10, 3) / nPr(10, 3)             -> 0.1666666667");
    puts("    hex(255) + 1                        -> 0x100");
    puts("    0.1 + 0.2                           -> 0.3");
    puts("");
}

/* ====================================================================== */
/*  Evaluation and output                                                 */
/* ====================================================================== */

static void print_error(const CalcError *err)
{
    printf("  Error: %s\n", err->message);
}

/*
 * Evaluate one expression for the REPL: print the expression and formatted
 * result, update Ans, and append the calculation to history on success.
 * Errors leave Ans and history untouched.
 */
static bool evaluate_expression(CalcSession *session, AngleMode mode,
                                const char *expression)
{
    EvalResult evaluation;
    CalcError err;
    char formatted[FORMAT_BUFFER_SIZE];

    if (!parser_eval(expression, mode, session_get_ans(session),
                     memory_recall(session), &evaluation, &err)) {
        print_error(&err);
        return false;
    }

    calc_error_clear(&err);
    if (!math_format_number(evaluation.value, evaluation.display_base,
                            formatted, sizeof(formatted), &err)) {
        print_error(&err);
        return false;
    }

    printf("  %s\n", expression);
    printf("  = %s\n", formatted);

    session_set_ans(session, evaluation.value);
    history_add(session, expression, formatted);
    return true;
}

/*
 * Evaluate an expression used as an operand of m+/m- without changing Ans or
 * history.  Display-base hints are validated but the formatted text is unused.
 */
static bool evaluate_operand(const CalcSession *session, AngleMode mode,
                             const char *expression, double *value_out)
{
    EvalResult evaluation;
    CalcError err;
    char scratch[FORMAT_BUFFER_SIZE];

    if (!parser_eval(expression, mode, session_get_ans(session),
                     memory_recall(session), &evaluation, &err)) {
        print_error(&err);
        return false;
    }

    calc_error_clear(&err);
    if (!math_format_number(evaluation.value, evaluation.display_base,
                            scratch, sizeof(scratch), &err)) {
        print_error(&err);
        return false;
    }

    *value_out = evaluation.value;
    return true;
}

static void handle_memory_update(CalcSession *session, AngleMode mode,
                                 bool add, const char *argument)
{
    double operand;
    double updated;
    char formatted[FORMAT_BUFFER_SIZE];
    CalcError err;
    bool ok;

    if (*argument == '\0') {
        operand = session_get_ans(session);
    } else if (!evaluate_operand(session, mode, argument, &operand)) {
        return;
    }

    if (add) {
        ok = memory_add(session, operand, &updated);
    } else {
        ok = memory_sub(session, operand, &updated);
    }

    if (!ok) {
        puts("  Error: Overflow: memory value is too large");
        return;
    }

    calc_error_clear(&err);
    if (!math_format_number(updated, BASE_DEC, formatted, sizeof(formatted),
                            &err)) {
        print_error(&err);
        return;
    }
    printf("  M = %s\n", formatted);
}

/* ====================================================================== */
/*  Command dispatch                                                      */
/* ====================================================================== */

/*
 * cmd and argument are NUL-terminated pieces of a mutable copy of the input.
 * Returning CMD_NOT_HANDLED sends the original, unsplit input to the parser
 * (this is how "MR + 5" works as an expression while "MR" alone is a command).
 */
static CommandResult handle_command(char *cmd, char *argument,
                                    CalcSession *session, AngleMode *mode)
{
    if (equal_ci(cmd, "exit") || equal_ci(cmd, "quit")) {
        puts("  Goodbye.");
        return CMD_EXIT;
    }

    if (equal_ci(cmd, "help")) {
        print_help();
        return CMD_HANDLED;
    }

    if (equal_ci(cmd, "mode")) {
        if (*argument == '\0') {
            *mode = (*mode == ANGLE_DEG) ? ANGLE_RAD : ANGLE_DEG;
            printf("  Angle mode switched to %s.\n", angle_mode_name(*mode));
        } else if (equal_ci(argument, "deg")) {
            *mode = ANGLE_DEG;
            puts("  Angle mode set to DEG (degrees).");
        } else if (equal_ci(argument, "rad")) {
            *mode = ANGLE_RAD;
            puts("  Angle mode set to RAD (radians).");
        } else {
            puts("  Usage: mode [deg|rad]");
        }
        return CMD_HANDLED;
    }

    if (equal_ci(cmd, "deg") || equal_ci(cmd, "rad")) {
        if (*argument != '\0') {
            printf("  Usage: %s\n", equal_ci(cmd, "deg") ? "deg" : "rad");
            return CMD_HANDLED;
        }
        *mode = equal_ci(cmd, "deg") ? ANGLE_DEG : ANGLE_RAD;
        printf("  Angle mode set to %s (%s).\n", angle_mode_name(*mode),
               (*mode == ANGLE_DEG) ? "degrees" : "radians");
        return CMD_HANDLED;
    }

    if (equal_ci(cmd, "history")) {
        if (*argument == '\0') {
            history_print(session);
        } else if (equal_ci(argument, "clear")) {
            history_clear(session);
            puts("  Calculation history cleared.");
        } else {
            puts("  Usage: history [clear]");
        }
        return CMD_HANDLED;
    }

    if (equal_ci(cmd, "clear")) {
        if (*argument == '\0' || equal_ci(argument, "history")) {
            history_clear(session);
            puts("  Calculation history cleared.");
        } else {
            puts("  Usage: clear");
        }
        return CMD_HANDLED;
    }

    if (equal_ci(cmd, "mc")) {
        if (*argument != '\0') {
            puts("  Usage: mc");
            return CMD_HANDLED;
        }
        memory_clear(session);
        puts("  Memory cleared (M = 0).");
        return CMD_HANDLED;
    }

    if (equal_ci(cmd, "mr")) {
        char formatted[FORMAT_BUFFER_SIZE];
        CalcError err;

        if (*argument != '\0') {
            /* "MR + 5" or "mr * 2": let the expression parser handle it. */
            return CMD_NOT_HANDLED;
        }

        calc_error_clear(&err);
        if (!math_format_number(memory_recall(session), BASE_DEC, formatted,
                                sizeof(formatted), &err)) {
            print_error(&err);
        } else {
            printf("  M = %s\n", formatted);
        }
        return CMD_HANDLED;
    }

    if (equal_ci(cmd, "m+") || equal_ci(cmd, "m-")) {
        handle_memory_update(session, *mode, equal_ci(cmd, "m+"), argument);
        return CMD_HANDLED;
    }

    return CMD_NOT_HANDLED;
}

/* ====================================================================== */
/*  REPL                                                                  */
/* ====================================================================== */

int main(void)
{
    CalcSession session;
    AngleMode mode = ANGLE_DEG; /* Casio-style default: degrees */
    char line[INPUT_BUFFER_SIZE];

    session_init(&session);
    print_banner(mode);

    for (;;) {
        char *expression;
        char work[INPUT_BUFFER_SIZE];
        char *cmd;
        char *cursor;
        char *argument;
        size_t length;
        CommandResult result;

        printf("calc [%s] > ", angle_mode_name(mode));
        fflush(stdout);

        if (fgets(line, sizeof(line), stdin) == NULL) {
            putchar('\n');
            break; /* EOF (Ctrl-D) exits cleanly */
        }

        length = strlen(line);
        if (length == sizeof(line) - 1 && line[length - 1] != '\n') {
            /* Discard the rest of an overlong line so the next read is clean. */
            int ch;
            while ((ch = getchar()) != '\n' && ch != EOF) {
                /* discard */
            }
            printf("  Error: Input line is too long (maximum %d characters).\n",
                   CALC_MAX_INPUT);
            continue;
        }

        expression = trim_whitespace(line);
        if (*expression == '\0') {
            continue;
        }

        /* Split a copy into command word and argument; keep expression intact. */
        copy_text(work, sizeof(work), expression);
        cmd = work;
        cursor = work;
        while (*cursor != '\0' && !isspace((unsigned char)*cursor)) {
            cursor++;
        }
        if (*cursor != '\0') {
            *cursor = '\0';
            cursor++;
            while (*cursor != '\0' && isspace((unsigned char)*cursor)) {
                cursor++;
            }
        }
        argument = cursor;

        result = handle_command(cmd, argument, &session, &mode);
        if (result == CMD_EXIT) {
            break;
        }
        if (result == CMD_HANDLED) {
            continue;
        }

        evaluate_expression(&session, mode, expression);
    }

    return 0;
}
