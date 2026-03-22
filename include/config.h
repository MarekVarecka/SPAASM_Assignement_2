/*
config.h

Global configuration — parsed from pabloshell.conf at startup.
All other modules (prompt, server, logger) read from g_config
instead of having their own separate config state.

Platform: Intel x86-64 / Linux
Author:   Marek Varečka
*/

#ifndef CONFIG_H
#define CONFIG_H

// Default config file path, can overwrite with -k option
#define CONFIG_DEFAULT_PATH  "pabloshell.conf"

// Field size limits
#define CFG_PATH_LEN    128
#define CFG_COLOR_LEN    32
#define CFG_SEP_LEN      16

// Prompt segment struct
typedef struct {
    int  enabled;           // determines if that segment will be printed out
    char fg[CFG_COLOR_LEN]; // foreground color, for text
    char bg[CFG_COLOR_LEN]; // background color
} cfg_segment_t;

// Master config struct used in whole program
typedef struct {
    char logfile[CFG_PATH_LEN]; // path to log file
    int  timeout;               // seconds of inactivity until quiting (0 - no timeout)

    // PROMPT PART
    char separator[CFG_SEP_LEN];// separator
    cfg_segment_t time_seg;
    cfg_segment_t user_seg;
    cfg_segment_t host_seg;

} shell_config_t;

/*
Global config instance — defined in config.c, extern everywhere

    Usage in any module:
    #include "config.h"
    if (g_config.timeout > 0) { ... }
*/

extern shell_config_t g_config;

/*
config_load()
    Parses config file into g_config
    Must be called once from main() before any other module uses g_config.
    Safe to call with NULL — uses CONFIG_DEFAULT_PATH.
    Unknown keys are logged as warnings and ignored.
    Missing keys retain their default values.
    Returns 0 on success, -1 if file could not be opened.
 */
int config_load(const char *path);

/*
config_dump()
    Writes the current g_config contents to the given fd.
    Used by -v startup logging and for debugging.
*/
void config_dump(int fd);

#endif /* CONFIG_H */
