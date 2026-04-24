/*
 * commands.h
 *
 * Declarations for all internal shell commands:
 *   help   — print author, usage, and command list
 *   quit   — close the connection the command arrived from
 *   halt   — shut down the entire server
 *   abort  — [task 4] forcefully close a specific connection by index
 *
 * Each command receives the file descriptor it was called from
 * so responses can be routed back to the correct client.
 *
 * Platform: Intel x86-64 / Linux
 * Author:   Marek Varečka
 */

#ifndef COMMANDS_H
#define COMMANDS_H

#include "shell.h"

/*
 * cmd_result_t
 * Return value for every internal command handler.
 * The executor and server loop use this to decide what to do next.
 */
typedef enum {
    CMD_OK        = 0,   /* command executed successfully, keep connection  */
    CMD_QUIT      = 1,   /* caller should close this specific connection    */
    CMD_HALT      = 2,   /* caller should shut down the entire server       */
    CMD_NOT_FOUND = 3,   /* token was not a recognised internal command     */
    CMD_ERROR     = 4    /* command found but failed during execution       */
} cmd_result_t;

/*
 * cmd_dispatch()
 * Entry point called by the executor for every input line.
 * Checks if the first token matches an internal command and
 * runs it if so.
 *
 * Parameters:
 *   line    — full null-terminated input line from the client
 *   from_fd — fd of the connection that sent the command
 *   srv     — pointer to global server state
 *
 * Returns CMD_NOT_FOUND if line is not an internal command,
 * so the executor can fall through to external command handling.
 */
cmd_result_t cmd_dispatch(const char *line, int from_fd, server_t *srv);

/*
 * Individual command handlers — also exposed so they can be
 * called directly from the server loop if needed.
 */
cmd_result_t cmd_help (int from_fd);
cmd_result_t cmd_quit (int from_fd, server_t *srv);
cmd_result_t cmd_halt (int from_fd, server_t *srv);
cmd_result_t cmd_abort(int from_fd, server_t *srv, int target_id);

#endif /* COMMANDS_H */
