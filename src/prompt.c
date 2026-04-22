/*
prompt.c

    Builds and displays the shell prompt as powerline-style segments.
    Segment configuration is read from g_config (pabloshell.conf).

System info gathered via libc:
    time     — gettimeofday() + localtime() + strftime()
    user     — getuid() + getpwuid()
    hostname — gethostname()

Platform: Intel x86-64 / Linux
Author:   Marek Varečka
*/

#include <stdio.h>
#include <string.h>
#include <unistd.h>    /* getuid(), gethostname(), write() */
#include <time.h>      /* localtime(), strftime()          */
#include <sys/time.h>  /* gettimeofday()                   */
#include <pwd.h>       /* struct passwd, getpwuid()        */

#include "prompt.h"
#include "config.h"
#include "debug.h"


typedef struct {
    const char *name;
    const char *fg_code;
    const char *bg_code;
} color_entry_t;

static const color_entry_t COLOR_TABLE[] = {
    { "black",          "\033[30m",  "\033[40m"  },
    { "red",            "\033[31m",  "\033[41m"  },
    { "green",          "\033[32m",  "\033[42m"  },
    { "yellow",         "\033[33m",  "\033[43m"  },
    { "blue",           "\033[34m",  "\033[44m"  },
    { "magenta",        "\033[35m",  "\033[45m"  },
    { "cyan",           "\033[36m",  "\033[46m"  },
    { "white",          "\033[37m",  "\033[47m"  },
    { "bright_black",   "\033[90m",  "\033[100m" },
    { "bright_red",     "\033[91m",  "\033[101m" },
    { "bright_green",   "\033[92m",  "\033[102m" },
    { "bright_yellow",  "\033[93m",  "\033[103m" },
    { "bright_blue",    "\033[94m",  "\033[104m" },
    { "bright_magenta", "\033[95m",  "\033[105m" },
    { "bright_cyan",    "\033[96m",  "\033[106m" },
    { "bright_white",   "\033[97m",  "\033[107m" },
    { "default",        "\033[39m",  "\033[49m"  },
    { NULL, NULL, NULL }
};

#define ANSI_RESET  "\033[0m"

extern shell_config_t g_config;

static const char *color_fg(const char *name)
{
    if (!name || name[0] == '\0') return "";
    for (int i = 0; COLOR_TABLE[i].name; i++) {
        if (strcmp(COLOR_TABLE[i].name, name) == 0)
            return COLOR_TABLE[i].fg_code;
    }
    DEBUG_WARN("unknown color name '%s' — using default", name);
    return "";
}

static const char *color_bg(const char *name)
{
    if (!name || name[0] == '\0') return "";
    for (int i = 0; COLOR_TABLE[i].name; i++) {
        if (strcmp(COLOR_TABLE[i].name, name) == 0)
            return COLOR_TABLE[i].bg_code;
    }
    DEBUG_WARN("unknown color name '%s' — using default", name);
    return "";
}

int prompt_build(char *out_buf)
{
    /* ── Gather system info ── */

    char time_str[8] = "??:??";
    struct timeval tv;
    if (gettimeofday(&tv, NULL) == 0) {
        struct tm *tm_info = localtime(&tv.tv_sec);
        if (tm_info)
            strftime(time_str, sizeof(time_str), "%H:%M", tm_info);
    }

    char username[64] = "unknown";
    struct passwd *pw = getpwuid(getuid());
    if (pw && pw->pw_name)
        strncpy(username, pw->pw_name, sizeof(username) - 1);

    char hostname[64] = "unknown";
    gethostname(hostname, sizeof(hostname) - 1);
    for (int i = 0; hostname[i]; i++) {
        if (hostname[i] == '.') { hostname[i] = '\0'; break; }
    }

    DEBUG_LOG("prompt: time=%s user=%s host=%s", time_str, username, hostname);


    /* ── Build each segment into a temp buffer then concat ── */

    char seg_time[128]  = "";
    char seg_user[128]  = "";
    char seg_host[128]  = "";

    if (g_config.time_seg.enabled)
        snprintf(seg_time, sizeof(seg_time), "%s%s %s %s%s%s%s%s",
            color_bg(g_config.time_seg.bg),
            color_fg(g_config.time_seg.fg),
            time_str,
            ANSI_RESET,
            color_fg(g_config.time_seg.bg),   // separator fg = this bg, sep bg = next fg
            color_bg(g_config.user_seg.bg),
            g_config.user_seg.enabled || g_config.host_seg.enabled ? g_config.separator: "",
            ANSI_RESET
        );

    if (g_config.user_seg.enabled)
        snprintf(seg_user, sizeof(seg_user), "%s%s %s%s%s",
            color_bg(g_config.user_seg.bg),
            color_fg(g_config.user_seg.fg),
            username,
            ANSI_RESET,
            color_fg(g_config.user_seg.bg)
        );

    if (g_config.host_seg.enabled)
        snprintf(seg_host, sizeof(seg_host), "%s%s@%s %s%s%s",
            color_bg(g_config.host_seg.bg),
            color_fg(g_config.host_seg.fg),
            hostname,
            ANSI_RESET,
            color_fg(g_config.host_seg.bg),
            g_config.separator);

    /* ── Concat all active segments into final output buffer ── */
    snprintf(out_buf, PROMPT_MAX_LEN, "%s%s%s%s",
             seg_time,
             seg_user,
             seg_host,
             ANSI_RESET " ");

    return 0;
}

/*
prompt_show()

    Builds the prompt then writes it to the given fd
    This allows showing the prompt both on the local terminal (fd=1)
    and over a socket connection to a remote client.

    Failures in prompt_build fall back to a static minimal prompt
    so the shell remains usable even if syscalls partially fail.
*/
void prompt_show(int fd) {
    char buf[PROMPT_MAX_LEN];

    if (prompt_build(buf) < 0) {
        const char *fallback = "shell$ ";
        if (fd == STDOUT_FILENO)
            write(STDERR_FILENO, "", 0); /* flush nothing — just a barrier */

        write(fd, "\r\n", 2);
        write(fd, fallback, 7);

        return;
    }

    write(fd, buf, strlen(buf));
}
