/*
 * commands.c
 *
 * Implementation of all internal shell commands.
 * Responses are written directly to the originating fd
 *
 * Internal commands implemented:
 *   help        — usage and author info
 *   quit        — close the calling connection
 *   halt        — stop accepting new connections and shut down
 *   abort n     — [task 4] forcefully terminate connection n by index
 *
 * Platform: Intel x86-64 / Linux
 * Author:   [Your Name]
 */

#include <string.h>    /* strcmp, strncmp, strtol */
#include <stdlib.h>    /* strtol                  */
#include <unistd.h>    /* close()                 */

#include "commands.h"
#include "shell.h"
#include "debug.h"

/* ─────────────────────────────────────────────────────────────
 * Internal helper: write a string literal to an fd.
 * Calculates length at runtime — avoids sizeof() pitfalls with
 * pointers passed as const char *.
 * ───────────────────────────────────────────────────────────── */

static void reply(int fd, const char *msg)
{
    int len = 0;
    while (msg[len]) len++;
    write(fd, msg, len);
}

/* ─────────────────────────────────────────────────────────────
 * cmd_help()
 *
 * Prints author, program purpose, usage, and the full list of
 * internal commands to from_fd.
 * Also called when the program is started with -h.
 * ───────────────────────────────────────────────────────────── */

cmd_result_t cmd_help(int from_fd)
{
    reply(from_fd,
        "\r\n"
        "┌─────────────────────────────────────────────┐\r\n"
        "│           SPaASM Shell  v" SHELL_VERSION "                │\r\n"
        "│  Author : Marek Varečka                     │\r\n"
        "│                                             │\r\n"
        "└─────────────────────────────────────────────┘\r\n"
        "\r\n"
        "Usage:\r\n"
        "  ./main              start in server mode (default)\r\n"
        "  ./main -s           start in server mode explicitly\r\n"
        "  ./main -c           start in client mode\r\n"
        "  ./main -p <port>    specify port to listen/connect on\r\n"
        "  ./main -v           enable verbose/debug output (stderr)\r\n"
        "  ./main -h           show this help and exit\r\n"
        "\r\n"
        "Internal commands:\r\n"
        "  help                show this help message\r\n"
        "  quit                close this connection\r\n"
        "  halt                shut down the entire server\r\n"
        "  abort <n>           forcefully close connection n\r\n"
        "\r\n"
        "Special characters:\r\n"
        "  #                   comment — rest of line is ignored\r\n"
        "  ;                   command separator\r\n"
        "  <                   redirect stdin from file\r\n"
        "  >                   redirect stdout to file\r\n"
        "  |                   pipe output of one command to next\r\n"
        "  \\                   line continuation\r\n"
        "\r\n"
    );

    DEBUG_LOG("help displayed to fd %d", from_fd);
    return CMD_OK;
}

/* ─────────────────────────────────────────────────────────────
 * cmd_quit()
 *
 * Signals the server loop to close the connection that sent
 * this command. The actual close() is done by the caller
 * (server.c) upon receiving CMD_QUIT — not here — so we do
 * not double-close the fd.
 * ───────────────────────────────────────────────────────────── */

cmd_result_t cmd_quit(int from_fd, server_t *srv)
{
    (void)srv; /* not needed here but kept for consistent signature */

    reply(from_fd, "Bye.\r\n");
    DEBUG_LOG("quit received on fd %d", from_fd);
    return CMD_QUIT;
}

/* ─────────────────────────────────────────────────────────────
 * cmd_halt()
 *
 * Sets srv->running = 0 which causes the server select() loop
 * to exit cleanly after the current iteration. All connections
 * are closed by server.c during teardown.
 * ───────────────────────────────────────────────────────────── */

cmd_result_t cmd_halt(int from_fd, server_t *srv)
{
    reply(from_fd, "Server shutting down.\r\n");
    DEBUG_LOG("halt received on fd %d — setting running=0", from_fd);
    srv->running = 0;
    return CMD_HALT;
}

/* ─────────────────────────────────────────────────────────────
 * cmd_abort()
 *
 * [Optional task 4] — forcefully closes connection target_id.
 *
 * target_id is the index into srv->connections[].
 * Validates the index, checks the slot is active, sends a
 * notice to the target fd, then closes and marks it free.
 *
 * The calling connection (from_fd) receives a confirmation or
 * an error message if the id is invalid.
 * ───────────────────────────────────────────────────────────── */

cmd_result_t cmd_abort(int from_fd, server_t *srv, int target_id)
{
    /* ── Validate index range ── */
    if (target_id < 0 || target_id >= MAX_CONNECTIONS) {
        reply(from_fd, "abort: connection index out of range.\r\n");
        DEBUG_ERR("abort called with invalid index %d from fd %d",
                  target_id, from_fd);
        return CMD_ERROR;
    }

    conn_t *target = &srv->connections[target_id];

    /* ── Check slot is actually active ── */
    if (!target->active) {
        reply(from_fd, "abort: no active connection at that index.\r\n");
        DEBUG_LOG("abort: slot %d not active (from fd %d)", target_id, from_fd);
        return CMD_ERROR;
    }

    /* ── Prevent aborting yourself ── */
    if (target->fd == from_fd) {
        reply(from_fd, "abort: use 'quit' to close your own connection.\r\n");
        return CMD_ERROR;
    }

    /* ── Notify the target before closing ── */
    reply(target->fd, "Connection aborted by server.\r\n");
    DEBUG_LOG("aborting connection %d (fd %d remote %s) requested by fd %d",
              target_id, target->fd, target->remote_addr, from_fd);

    /* ── Remove from select() fd_set and close ── */
    FD_CLR(target->fd, &srv->active_fds);
    close(target->fd);

    /* ── Mark slot as free ── */
    target->fd     = -1;
    target->active =  0;
    target->remote_addr[0] = '\0';
    srv->conn_count--;

    /* ── Confirm to the caller ── */
    reply(from_fd, "abort: connection closed.\r\n");
    return CMD_OK;
}

cmd_result_t cmd_cd(int from_fd, const char *path)
{
    /* cd with no argument goes to HOME */
    if (!path || path[0] == '\0') {
        path = getenv("HOME");
        if (!path) {
            write(from_fd, "cd: HOME not set\r\n", 18);
            return CMD_ERROR;
        }
    }

    if (chdir(path) < 0) {
        char buf[256];
        snprintf(buf, sizeof(buf), "cd: %s: No such file or directory\r\n", path);
        int len = 0; while (buf[len]) len++;
        write(from_fd, buf, len);
        return CMD_ERROR;
    }

    DEBUG_LOG("cd to '%s' on fd %d", path, from_fd);
    return CMD_OK;
}

/* ─────────────────────────────────────────────────────────────
 * cmd_dispatch()
 *
 * Tokenises the first word of line and routes to the correct
 * handler. Returns CMD_NOT_FOUND if no internal command matches
 * so executor.c can handle it as an external command.
 *
 * Handles:
 *   "help"
 *   "quit"
 *   "halt"
 *   "abort <n>"
 * ───────────────────────────────────────────────────────────── */

cmd_result_t cmd_dispatch(const char *line, int from_fd, server_t *srv)
{
    /* Skip leading whitespace */
    while (*line == ' ' || *line == '\t') line++;

    /* ── help ── */
    if (strncmp(line, "help", 4) == 0 &&
        (line[4] == '\0' || line[4] == ' ' || line[4] == '\r' || line[4] == '\n')) {
        return cmd_help(from_fd);
    }

    /* ── quit ── */
    if (strncmp(line, "quit", 4) == 0 &&
        (line[4] == '\0' || line[4] == ' ' || line[4] == '\r' || line[4] == '\n')) {
        return cmd_quit(from_fd, srv);
    }

    /* ── halt ── */
    if (strncmp(line, "halt", 4) == 0 &&
        (line[4] == '\0' || line[4] == ' ' || line[4] == '\r' || line[4] == '\n')) {
        return cmd_halt(from_fd, srv);
    }

    /* ── cd ── */
    if (strncmp(line, "cd", 2) == 0 &&
        (line[2] == '\0' || line[2] == ' ' || line[2] == '\t' ||
        line[2] == '\r' || line[2] == '\n')) {

        const char *arg = line + 2;
        while (*arg == ' ' || *arg == '\t') arg++;  /* skip spaces */
        return cmd_cd(from_fd, arg);
    }

    /* ── abort n ── [task 4] */
    if (strncmp(line, "abort", 5) == 0 &&
        (line[5] == ' ' || line[5] == '\t')) {
        const char *arg = line + 5;
        while (*arg == ' ' || *arg == '\t') arg++;

        if (*arg == '\0') {
            reply(from_fd, "Usage: abort <connection_id>\r\n");
            return CMD_ERROR;
        }

        /* Parse connection index — strtol is safe here (stdlib, not syscall) */
        char *endptr;
        long id = strtol(arg, &endptr, 10);
        if (endptr == arg || (*endptr != '\0' && *endptr != '\r' && *endptr != '\n')) {
            reply(from_fd, "abort: argument must be a numeric connection id.\r\n");
            return CMD_ERROR;
        }

        return cmd_abort(from_fd, srv, (int)id);
    }

    /* No internal command matched */
    return CMD_NOT_FOUND;
}

