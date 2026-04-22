/*
 * strutils.h
 *
 * String utility library — optional task 10.
 * Compiled as a separate static library (libstrutils.a) and
 * linked into the main binary at build time.
 *
 * Provides input line processing utilities used by both
 * executor.c (tokenisation, special char detection) and
 * commands.c (whitespace trimming, argument parsing).
 *
 * No dynamic memory allocation is used — all functions operate
 * on caller-provided buffers to keep the shell predictable.
 *
 * Platform: Intel x86-64 / Linux
 * Author:   Marek Varečka
 */

#ifndef STRUTILS_H
#define STRUTILS_H

/* Maximum number of tokens returned by str_tokenise() */
#define STRUTILS_MAX_TOKENS 64

/* ── Special character detection ───────────────────────────── */

/*
 * str_has_special()
 * Returns 1 if the string contains any shell special character:
 *   # ; < > | \
 * Returns 0 otherwise.
 * Used by executor.c to decide whether full parsing is needed.
 */
int str_has_special(const char *s);

/*
 * str_find_special()
 * Returns a pointer to the first special character found in s,
 * or NULL if none exist.
 */
const char *str_find_special(const char *s);

/* ── Whitespace handling ─────────────────────────────────────  */

/*
 * str_trim()
 * Removes leading and trailing whitespace (space, tab, \r, \n)
 * from s in-place. Returns a pointer to the trimmed start
 * (which may point inside the original buffer).
 * The original buffer is modified (trailing spaces nulled).
 */
char *str_trim(char *s);

/*
 * str_ltrim()
 * Removes leading whitespace only. Returns pointer into s.
 * Does not modify the buffer.
 */
const char *str_ltrim(const char *s);

/* ── Tokenisation ───────────────────────────────────────────── */

/*
 * str_tokenise()
 * Splits src into whitespace-delimited tokens, writing pointers
 * into the tokens[] array (max STRUTILS_MAX_TOKENS entries).
 * src is modified in-place (nulls inserted at token boundaries).
 * Returns the number of tokens found.
 *
 * Example:
 *   "ls -la /tmp"  ->  tokens = ["ls", "-la", "/tmp"], returns 3
 */
int str_tokenise(char *src, char *tokens[], int max_tokens);

/*
 * str_tokenise_by()
 * Same as str_tokenise() but splits on a specific delimiter
 * character instead of whitespace.
 * Used for splitting on ';' (command separator).
 *
 * Example (delim = ';'):
 *   "ls ; pwd"  ->  tokens = ["ls ", " pwd"], returns 2
 */
int str_tokenise_by(char *src, char delim, char *tokens[], int max_tokens);

/* ── Comment stripping ──────────────────────────────────────── */

/*
 * str_strip_comment()
 * Truncates s at the first unquoted '#' character by writing
 * a null terminator there. Modifies s in-place.
 * Returns a pointer to s.
 *
 * Example:
 *   "ls -la  # list files"  ->  "ls -la  "
 */
char *str_strip_comment(char *s);

/* ── Line continuation ──────────────────────────────────────── */

/*
 * str_has_continuation()
 * Returns 1 if the line ends with '\' (backslash), indicating
 * the command continues on the next input line.
 * The trailing backslash is removed from s if found.
 */
int str_has_continuation(char *s);

/* ── Misc helpers ───────────────────────────────────────────── */

/*
 * str_copy()
 * Copies at most n-1 bytes from src into dst, always
 * null-terminates. Returns dst.
 * Replaces strncpy() with a safer, clearer alternative.
 */
char *str_copy(char *dst, const char *src, int n);

/*
 * str_equals()
 * Returns 1 if a and b are identical strings, 0 otherwise.
 * Thin wrapper around strcmp for readability.
 */
int str_equals(const char *a, const char *b);

/*
 * str_starts_with()
 * Returns 1 if s begins with the prefix string, 0 otherwise.
 */
int str_starts_with(const char *s, const char *prefix);

#endif /* STRUTILS_H */
