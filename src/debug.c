/*
 * debug.c
 * FOR OPTIONAL TASK 13
 * Implements the global verbose flag and its initializer.
 * The actual logging is done via macros in debug.h
 *
 * Platform: Intel x86-64 / Linux
 * Author:   Marek Varečka
 */

#include "debug.h"
#include <unistd.h>

/* Definition of the global verbose flag — declared extern in debug.h */
int g_verbose = 0;
int g_color = 0;

/*
 * debug_init()
 * Must be called once from main() after argument parsing.
 * Sets g_verbose so all DEBUG_LOG calls behave correctly.
 */
void debug_init(int verbose)
{
    g_verbose = verbose;
    g_color = verbose && isatty(STDERR_FILENO);
}
