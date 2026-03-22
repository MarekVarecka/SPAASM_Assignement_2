/*
 * strutils.c
 *
 * Implementation of the string utility library (task 10).
 * This file is compiled separately into libstrutils.a and
 * linked into the main binary — satisfying the requirement
 * that at least one command uses functions from an independently
 * compiled and linked library.
 *
 * All functions operate on fixed-size caller buffers.
 * No malloc/free, no global state.
 *
 * Platform: Intel x86-64 / Linux
 * Author:   [Your Name]
 */

#include <string.h>    /* strcmp, strlen — formatting/comparison only */
#include "strutils.h"

/* ─────────────────────────────────────────────────────────────
 * Internal helper: check if a character is a shell special char
 * ───────────────────────────────────────────────────────────── */

static int is_special(char c)
{
    return (c == '#' || c == ';' || c == '<' ||
            c == '>' || c == '|' || c == '\\');
}

static int is_whitespace(char c)
{
    return (c == ' ' || c == '\t' || c == '\r' || c == '\n');
}

/* ─────────────────────────────────────────────────────────────
 * str_has_special()
 * ───────────────────────────────────────────────────────────── */

int str_has_special(const char *s)
{
    while (*s) {
        if (is_special(*s)) return 1;
        s++;
    }
    return 0;
}

/* ─────────────────────────────────────────────────────────────
 * str_find_special()
 * ───────────────────────────────────────────────────────────── */

const char *str_find_special(const char *s)
{
    while (*s) {
        if (is_special(*s)) return s;
        s++;
    }
    return (const char *)0;
}

/* ─────────────────────────────────────────────────────────────
 * str_ltrim()
 * ───────────────────────────────────────────────────────────── */

const char *str_ltrim(const char *s)
{
    while (*s && is_whitespace(*s)) s++;
    return s;
}

/* ─────────────────────────────────────────────────────────────
 * str_trim()
 * ───────────────────────────────────────────────────────────── */

char *str_trim(char *s)
{
    /* Left trim — advance pointer */
    char *start = s;
    while (*start && is_whitespace(*start)) start++;

    /* Right trim — null out trailing whitespace */
    int len = 0;
    while (start[len]) len++;
    while (len > 0 && is_whitespace(start[len - 1])) {
        start[len - 1] = '\0';
        len--;
    }

    /*
     * Shift trimmed content to the beginning of the original buffer
     * so the caller can still use their original pointer.
     */
    if (start != s) {
        int i = 0;
        while (start[i]) {
            s[i] = start[i];
            i++;
        }
        s[i] = '\0';
    }

    return s;
}

/* ─────────────────────────────────────────────────────────────
 * str_tokenise()
 * Splits on any whitespace. Skips runs of multiple spaces.
 * ───────────────────────────────────────────────────────────── */

int str_tokenise(char *src, char *tokens[], int max_tokens)
{
    int count = 0;
    char *p = src;

    while (*p && count < max_tokens) {
        /* Skip leading whitespace between tokens */
        while (*p && is_whitespace(*p)) p++;
        if (*p == '\0') break;

        /* Record start of this token */
        tokens[count++] = p;

        /* Advance to end of token */
        while (*p && !is_whitespace(*p)) p++;

        /* Null-terminate the token */
        if (*p) {
            *p = '\0';
            p++;
        }
    }

    /* Null-terminate the tokens array for execvp compatibility */
    if (count < max_tokens) tokens[count] = (char *)0;

    return count;
}

/* ─────────────────────────────────────────────────────────────
 * str_tokenise_by()
 * Splits on a specific delimiter character.
 * ───────────────────────────────────────────────────────────── */

int str_tokenise_by(char *src, char delim, char *tokens[], int max_tokens)
{
    int count = 0;
    char *p = src;

    tokens[count++] = p;

    while (*p && count < max_tokens) {
        if (*p == delim) {
            *p = '\0';     /* terminate current token */
            p++;
            tokens[count++] = p;   /* next token starts here */
        } else {
            p++;
        }
    }

    if (count < max_tokens) tokens[count] = (char *)0;
    return count;
}

/* ─────────────────────────────────────────────────────────────
 * str_strip_comment()
 * ───────────────────────────────────────────────────────────── */

char *str_strip_comment(char *s)
{
    char *p = s;
    while (*p) {
        if (*p == '#') {
            *p = '\0';
            break;
        }
        p++;
    }
    return s;
}

/* ─────────────────────────────────────────────────────────────
 * str_has_continuation()
 * ───────────────────────────────────────────────────────────── */

int str_has_continuation(char *s)
{
    int len = 0;
    while (s[len]) len++;

    /* Walk back past any trailing whitespace */
    int i = len - 1;
    while (i >= 0 && is_whitespace(s[i])) i--;

    if (i >= 0 && s[i] == '\\') {
        s[i] = '\0';   /* strip the backslash */
        return 1;
    }
    return 0;
}

/* ─────────────────────────────────────────────────────────────
 * str_copy()
 * ───────────────────────────────────────────────────────────── */

char *str_copy(char *dst, const char *src, int n)
{
    int i = 0;
    while (i < n - 1 && src[i]) {
        dst[i] = src[i];
        i++;
    }
    dst[i] = '\0';
    return dst;
}

/* ─────────────────────────────────────────────────────────────
 * str_equals()
 * ───────────────────────────────────────────────────────────── */

int str_equals(const char *a, const char *b)
{
    return strcmp(a, b) == 0;
}

/* ─────────────────────────────────────────────────────────────
 * str_starts_with()
 * ───────────────────────────────────────────────────────────── */

int str_starts_with(const char *s, const char *prefix)
{
    while (*prefix) {
        if (*s != *prefix) return 0;
        s++;
        prefix++;
    }
    return 1;
}
