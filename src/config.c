/*
config.c

 Parses pabloshell.conf into the global g_config struct.

Parsing rules:
    - Lines starting with '#' are comments
    - Empty lines are ignored
    - Key=value pairs are separated by '='
    - String values may be quoted with double quotes
    - Unknown keys produce a warning and are skipped

Platform: Intel x86-64 / Linux
Author:   Marek Varečka
*/

#include <stdio.h>      /* fprintf, stderr          */
#include <stdlib.h>     /* atoi, exit               */
#include <string.h>     /* strcmp                   */
#include <unistd.h>     /* STDOUT_FILENO            */

#include "config.h"
#include "debug.h"

/*
    Global config instance with compiled-in defaults
*/

shell_config_t g_config = {
    .logfile   = "",    // logs to stderr
    .timeout   = 0,     // no timeout
    .separator = "",    // no separator
    // .separator = "\ue0b0",    // arrow separator

    .time_seg  = { 1, "green",  ""  },
    .user_seg  = { 1, "green",  ""  },
    .host_seg  = { 1, "green",  ""  },
};

/*
 * unicode_to_utf8()
 * Converts a Unicode codepoint to UTF-8 bytes written into dst.
 * Returns number of bytes written (1-3 for BMP codepoints).
 */
static int unicode_to_utf8(unsigned int cp, char *dst)
{
    if (cp <= 0x7F) {
        dst[0] = (char)cp;
        return 1;
    } else if (cp <= 0x7FF) {
        dst[0] = (char)(0xC0 | (cp >> 6));
        dst[1] = (char)(0x80 | (cp & 0x3F));
        return 2;
    } else {
        dst[0] = (char)(0xE0 | (cp >> 12));
        dst[1] = (char)(0x80 | ((cp >> 6) & 0x3F));
        dst[2] = (char)(0x80 | (cp & 0x3F));
        return 3;
    }
}

/*
 * parse_string_value()
 * Post-processes a raw value string from parse_line():
 *   - Strips surrounding double quotes if present
 *   - Decodes \uXXXX unicode escapes into UTF-8 bytes
 *   - Unquoted values are copied as-is
 *
 * Writes result into dst (dst_len bytes max, null-terminated).
 */
static void parse_string_value(const char *raw, char *dst, int dst_len)
{
    int quoted = (*raw == '"');
    if (quoted) raw++;

    int i = 0;
    while (*raw && i < dst_len - 1) {

        if (quoted && *raw == '"') break;

        /* Decode \uXXXX — works in both quoted and unquoted values */
        if (raw[0] == '\\' && raw[1] == 'u' &&
            raw[2] && raw[3] && raw[4] && raw[5]) {

            unsigned int cp = 0;
            for (int j = 2; j <= 5; j++) {
                char c = raw[j];
                unsigned int d = 0;
                if      (c >= '0' && c <= '9') d = (unsigned int)(c - '0');
                else if (c >= 'a' && c <= 'f') d = (unsigned int)(c - 'a' + 10);
                else if (c >= 'A' && c <= 'F') d = (unsigned int)(c - 'A' + 10);
                cp = cp * 16 + d;
            }

            char utf8[4];
            int nbytes = unicode_to_utf8(cp, utf8);
            for (int b = 0; b < nbytes && i < dst_len - 1; b++)
                dst[i++] = utf8[b];

            raw += 6;
            continue;
        }

        dst[i++] = *raw++;
    }

    dst[i] = '\0';
}

/*
parse_line()

    Splits one line at '=' into key and raw value strings.
    Returns 1 if a valid key=value pair was found, 0 otherwise.
*/
static int parse_line(char *line,
                      char *key,
                      char *val) {

    char *p = line;

    // skip leading white chars from line
    while (*p == ' ' || *p == '\t') p++;

    // skip comments and empty lines
    if (*p == '#' || *p == '\n' || *p == '\r' || *p == '\0')
        return 0;

    // separate the key
    char *eq = strchr(p, '=');
    if (!eq) return 0;

    int key_len = (int)(eq - p);


    strncpy(key, p, (size_t)key_len);
    key[key_len] = '\0'; // terminate the string

    // trim white chars from key
    int k = key_len - 1;
    while (k >= 0 && (key[k] == ' ' || key[k] == '\t'))
        key[k--] = '\0';

    // separate the value
    char *val_start = eq + 1;

    // trim white space between '=' and value
    while (*val_start == ' ' || *val_start == '\t') val_start++;

    // find end of line
    char *eol       = val_start;
    while (*eol && *eol != '\n' && *eol != '\r') eol++;

    int   val_len   = (int)(eol - val_start);

    strncpy(val, val_start, (size_t)val_len);
    val[val_len] = '\0';

    // trim trailing white chars from value
    int v = val_len - 1;
    while (v >= 0 && (val[v] == ' ' || val[v] == '\t'))
        val[v--] = '\0';

    return 1;
}

/*
config_load

    Reads config file and parses values into g_config
*/
int config_load(const char *path) {

    const char *fpath = path ? path : CONFIG_DEFAULT_PATH;

    FILE *f = fopen(fpath, "r");
    if (!f) {
        DEBUG_WARN("failed to open config file '%s'", fpath);
        return -1;
    }

    char line[256];
    char key[64];
    char val[128];

    while (fgets(line, sizeof(line), f)) {
        if (!parse_line(line, key, val))
            continue;

        DEBUG_LOG("config: [%s] = [%s]", key, val);


        if (strcmp(key, "logfile") == 0)
            strncpy(g_config.logfile, val, CFG_PATH_LEN - 1);

        else if (strcmp(key, "timeout") == 0)
            g_config.timeout = atoi(val);

        // Prompt separator
        else if (strcmp(key, "separator") == 0)
            parse_string_value(val, g_config.separator, CFG_SEP_LEN);

        // SEGMENTS
        // Time segment
        else if (strcmp(key, "time") == 0)
            g_config.time_seg.enabled = atoi(val);
        else if (strcmp(key, "fg_time") == 0)
            strncpy(g_config.time_seg.fg, val, CFG_COLOR_LEN - 1);
        else if (strcmp(key, "bg_time") == 0)
            strncpy(g_config.time_seg.bg, val, CFG_COLOR_LEN - 1);

        // User segment
        else if (strcmp(key, "user")       == 0)
            g_config.user_seg.enabled = atoi(val);
        else if (strcmp(key, "fg_user")    == 0)
            strncpy(g_config.user_seg.fg, val, CFG_COLOR_LEN - 1);
        else if (strcmp(key, "bg_user")    == 0)
            strncpy(g_config.user_seg.bg, val, CFG_COLOR_LEN - 1);

        // Hostname segment
        else if (strcmp(key, "hostname")   == 0)
            g_config.host_seg.enabled = atoi(val);
        else if (strcmp(key, "fghostname") == 0)
            strncpy(g_config.host_seg.fg, val, CFG_COLOR_LEN - 1);
        else if (strcmp(key, "bghostname") == 0)
            strncpy(g_config.host_seg.bg, val, CFG_COLOR_LEN - 1);

        else
            DEBUG_WARN("unknown config key '%s' — ignored", key);
    }

    fclose(f);
    DEBUG_LOG("config loaded from '%s'", fpath);
    return 0;
}

/*
config_dump()

    Prints all current config values to fd.
    Called during verbose startup so you can verify what was loaded.
*/

void config_dump(int fd)
{
    char buf[1024];
    int  n = snprintf(buf, sizeof(buf),
        "\n--- CURRENT LOADED CONFIG FOR PABLOSHELL ---\n"
        "logfile   : %s\n"
        "timeout   : %d\n"
        "separator : (utf8 bytes)\n"
        "time      : enabled=%d  fg=%-14s bg=%s\n"
        "user      : enabled=%d  fg=%-14s bg=%s\n"
        "hostname  : enabled=%d  fg=%-14s bg=%s\n"
        "-------------------------\n",
        g_config.logfile[0] ? g_config.logfile : "(disabled)",
        g_config.timeout,
        g_config.time_seg.enabled, g_config.time_seg.fg, g_config.time_seg.bg,
        g_config.user_seg.enabled, g_config.user_seg.fg, g_config.user_seg.bg,
        g_config.host_seg.enabled, g_config.host_seg.fg, g_config.host_seg.bg
    );

    write(fd, buf, n);
}
