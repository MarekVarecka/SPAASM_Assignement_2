/*
 * executor.h
 *
 * Declarations for the command execution engine.
 * Handles parsing of special characters and launching
 * external commands via fork/exec with full support for:
 *
 *   #   comment stripping
 *   ;   command separator (multiple commands per line)
 *   <   stdin redirection from file
 *   >   stdout redirection to file
 *   |   pipe between two commands
 *   \   line continuation (consumed by input layer)
 *
 * All process management uses raw syscalls:
 *   fork, execvp, wait, pipe, dup2, open, close
 *
 * popen() and similar wrappers are explicitly NOT used
 * per the assignment requirements.
 *
 * Platform: Intel x86-64 / Linux
 * Author:   [Your Name]
 */

#ifndef EXECUTOR_H
#define EXECUTOR_H

#include "shell.h"

/*
 * exec_result_t
 * Return value from the executor — tells the server loop
 * what happened after attempting to run a line.
 */
typedef enum {
    EXEC_OK       = 0,   /* command ran successfully                  */
    EXEC_QUIT     = 1,   /* internal quit command was encountered     */
    EXEC_HALT     = 2,   /* internal halt command was encountered     */
    EXEC_ERROR    = 3,   /* execution failed (fork, exec, etc.)       */
    EXEC_EMPTY    = 4    /* line was empty or comment-only            */
} exec_result_t;

/*
 * executor_run()
 * Main entry point. Takes a raw input line, strips comments,
 * splits on ';', and dispatches each segment for execution.
 *
 * Each segment is checked against internal commands first
 * (via cmd_dispatch), then executed as an external command.
 *
 * Parameters:
 *   line    — null-terminated raw input line from client
 *   from_fd — fd to send output/errors back to
 *   srv     — global server state (needed for internal cmds)
 *
 * Returns the most significant result across all segments
 * (HALT > QUIT > ERROR > OK > EMPTY).
 */
exec_result_t executor_run(char *line, int from_fd, server_t *srv);

/*
 * exec_single()
 * Executes a single command segment (no ';' separators).
 * Handles pipe chains and redirections internally.
 * Called by executor_run() for each ';'-split segment.
 */
exec_result_t exec_single(char *segment, int from_fd, server_t *srv);

/*
 * exec_pipeline()
 * Executes a pipeline of two or more commands connected by '|'.
 * Each command in the array is run as a child process with
 * pipes connecting stdout of command[n] to stdin of command[n+1].
 *
 * Parameters:
 *   cmds     — array of command strings split on '|'
 *   n_cmds   — number of commands in the pipeline
 *   from_fd  — fd for final output destination
 */
exec_result_t exec_pipeline(char **cmds, int n_cmds, int from_fd);

/*
 * exec_simple()
 * Executes a single command with optional < and > redirection.
 * Forks a child, sets up redirections via dup2, then calls execvp.
 *
 * Parameters:
 *   argv     — null-terminated argument array (argv[0] = program)
 *   in_fd    — stdin source  (-1 = inherit, >= 0 = use this fd)
 *   out_fd   — stdout target (-1 = inherit, >= 0 = use this fd)
 *   from_fd  — fd for error messages back to client
 */
exec_result_t exec_simple(char **argv, int in_fd, int out_fd, int from_fd);

#endif /* EXECUTOR_H */
