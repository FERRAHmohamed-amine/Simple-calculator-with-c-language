#include "memory.h"

#include <math.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

static void copy_string(char *destination, size_t destination_size,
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

void session_init(CalcSession *session)
{
    if (session == NULL) {
        return;
    }
    memset(session, 0, sizeof(*session));
    session->memory = 0.0;
    session->ans = 0.0;
    session->history_start = 0;
    session->history_count = 0;
    session->next_id = 1;
}

/* ====================================================================== */
/*  Memory register                                                       */
/* ====================================================================== */

void memory_clear(CalcSession *session)
{
    if (session != NULL) {
        session->memory = 0.0;
    }
}

bool memory_add(CalcSession *session, double value, double *out_value)
{
    double updated;

    if (session == NULL) {
        return false;
    }
    updated = session->memory + value;
    if (!isfinite(updated)) {
        return false;
    }
    session->memory = updated;
    if (out_value != NULL) {
        *out_value = updated;
    }
    return true;
}

bool memory_sub(CalcSession *session, double value, double *out_value)
{
    double updated;

    if (session == NULL) {
        return false;
    }
    updated = session->memory - value;
    if (!isfinite(updated)) {
        return false;
    }
    session->memory = updated;
    if (out_value != NULL) {
        *out_value = updated;
    }
    return true;
}

double memory_recall(const CalcSession *session)
{
    return (session != NULL) ? session->memory : 0.0;
}

/* ====================================================================== */
/*  Ans register                                                          */
/* ====================================================================== */

void session_set_ans(CalcSession *session, double value)
{
    if (session != NULL) {
        session->ans = value;
    }
}

double session_get_ans(const CalcSession *session)
{
    return (session != NULL) ? session->ans : 0.0;
}

/* ====================================================================== */
/*  Calculation history (circular buffer, last 20 successful results)     */
/* ====================================================================== */

void history_add(CalcSession *session, const char *expression,
                 const char *result)
{
    HistoryEntry *entry;
    size_t slot;
    time_t now;
    struct tm *local_time;

    if (session == NULL) {
        return;
    }

    if (session->history_count < HISTORY_MAX) {
        slot = (session->history_start + session->history_count) % HISTORY_MAX;
        session->history_count++;
    } else {
        /* Buffer is full: overwrite the oldest entry. */
        slot = session->history_start;
        session->history_start = (session->history_start + 1) % HISTORY_MAX;
    }

    entry = &session->history[slot];
    memset(entry, 0, sizeof(*entry));
    entry->id = session->next_id++;
    copy_string(entry->expression, sizeof(entry->expression), expression);
    copy_string(entry->result, sizeof(entry->result), result);

    now = time(NULL);
    local_time = localtime(&now);
    if (local_time == NULL ||
        strftime(entry->timestamp, sizeof(entry->timestamp),
                 "%H:%M:%S", local_time) == 0) {
        copy_string(entry->timestamp, sizeof(entry->timestamp), "??:??:??");
    }
}

void history_clear(CalcSession *session)
{
    if (session == NULL) {
        return;
    }
    memset(session->history, 0, sizeof(session->history));
    session->history_start = 0;
    session->history_count = 0;
    session->next_id = 1;
}

void history_print(const CalcSession *session)
{
    size_t offset;

    if (session == NULL || session->history_count == 0) {
        printf("  Calculation history is empty.\n");
        return;
    }

    printf("  Calculation History (last %zu, capacity %d)\n",
           session->history_count, HISTORY_MAX);
    printf("  ----------------------------------------------------------------\n");

    for (offset = 0; offset < session->history_count; offset++) {
        size_t slot = (session->history_start + offset) % HISTORY_MAX;
        const HistoryEntry *entry = &session->history[slot];

        printf("  #%-3lu [%s]  %s  = %s\n",
               entry->id, entry->timestamp, entry->expression, entry->result);
    }
}
