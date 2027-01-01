#ifndef MEMORY_H
#define MEMORY_H

#include <stdbool.h>
#include <stddef.h>

#define HISTORY_MAX 20
#define HISTORY_EXPR_MAX 256
#define HISTORY_RESULT_MAX 96

typedef struct {
    unsigned long id; /* monotonically increasing calculation number */
    char timestamp[16]; /* HH:MM:SS local time */
    char expression[HISTORY_EXPR_MAX];
    char result[HISTORY_RESULT_MAX];
} HistoryEntry;

typedef struct {
    double memory; /* independent memory register (M+, M-, MR, MC) */
    double ans;    /* previous successful result (Ans) */

    /* Circular buffer holding the most recent HISTORY_MAX calculations. */
    HistoryEntry history[HISTORY_MAX];
    size_t history_start; /* index of the oldest entry while full */
    size_t history_count; /* number of valid entries: 0..HISTORY_MAX */
    unsigned long next_id;
} CalcSession;

/* Initialise all registers and history. */
void session_init(CalcSession *session);

/* ---- Memory register ------------------------------------------------- */

void memory_clear(CalcSession *session);
bool memory_add(CalcSession *session, double value, double *out_value);
bool memory_sub(CalcSession *session, double value, double *out_value);
double memory_recall(const CalcSession *session);

/* ---- Ans register ---------------------------------------------------- */

void session_set_ans(CalcSession *session, double value);
double session_get_ans(const CalcSession *session);

/* ---- History --------------------------------------------------------- */

void history_add(CalcSession *session, const char *expression,
                 const char *result);
void history_clear(CalcSession *session);
void history_print(const CalcSession *session);

#endif /* MEMORY_H */
