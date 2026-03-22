/*
debug.h

FOR OPTIONAL TASK 13

    When the program is started with -v, debug messages are printed
    to stderr. In normal mode, DEBUG_LOG compiles to nothing —
    zero runtime cost.

    Defined as macros because of __FILE__, ... in debug messages;
    if defined as functions in debug.c, we could not determine from where it was called. This is easier

Platform: Intel x86-64 / Linux
Author:   Marek Varečka
*/

#ifndef DEBUG_H

#define DEBUG_H

#include <stdio.h>


/*
GLOBAL FLAG
    default value = 0
    set to 1 in main when -v argument is passed
    declared extern here, defined in debug.c
*/
extern int g_verbose;

/*
GLOBAL FLAG
    1 = output is stderr
    0 = output is file/pipe
    used to not print gibberish into files but colors into terminal
*/
extern int g_color;

#define CLR_GRAY   (g_color ? "\033[90m" : "")
#define CLR_BOLD   (g_color ? "\033[1m"  : "")
#define CLR_CYAN   (g_color ? "\033[96m" : "")  // DEBUG tag
#define CLR_RED    (g_color ? "\033[91m" : "")  // ERROR tag
#define CLR_YELLOW (g_color ? "\033[33m" : "")  // WARNING tag
#define CLR_RESET  (g_color ? "\033[0m"  : "")  // reset the color to normal

 /*
DEBUG_LOG macro
    prints formatted message
    shows also file, line and function for context
*/
#define DEBUG_LOG(fmt, ...) \
    do { \
        if (g_verbose) { \
            fprintf(stderr, "%s%s:%d%s %s[DEBUG]%s %s%s():%s " fmt "\n", \
                CLR_GRAY,  __FILE__, __LINE__, CLR_RESET, \
                CLR_CYAN,  CLR_RESET, \
                CLR_BOLD,  __func__,  CLR_RESET, \
                ##__VA_ARGS__); \
        } \
    } while(0)

 /*
DEBUG_ERR macro
    same as log, but for errors
*/

#define DEBUG_ERR(fmt, ...) \
    do { \
        if (g_verbose) { \
            fprintf(stderr, "%s%s:%d%s %s[ERROR]%s %s%s():%s " fmt "\n", \
                CLR_GRAY,  __FILE__, __LINE__, CLR_RESET, \
                CLR_RED,   CLR_RESET, \
                CLR_BOLD,  __func__,  CLR_RESET, \
                ##__VA_ARGS__); \
        } \
    } while(0)

/*
WARNING macro
    same as log, but for warnings
*/
#define DEBUG_WARN(fmt, ...) \
    do { \
        if (g_verbose) { \
            fprintf(stderr, "%s%s:%d%s %s[WARN]%s %s%s():%s " fmt "\n", \
                CLR_GRAY,  __FILE__, __LINE__, CLR_RESET, \
                CLR_YELLOW,   CLR_RESET, \
                CLR_BOLD,  __func__,  CLR_RESET, \
                ##__VA_ARGS__); \
        } \
    } while(0)

/*
debug_init()
    sets the global verbose flag
    called once from main().
*/
void debug_init(int verbose);

#endif /* DEBUG_H */
