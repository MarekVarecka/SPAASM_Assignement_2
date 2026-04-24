/*
 * executor.c
 *
 * Command execution engine for the interactive shell.
 *
 * Platform: Intel x86-64 / Linux
 * Author:   Marek Varečka
 */

#define _GNU_SOURCE
#include <fcntl.h>
#include <unistd.h>
#include <sys/wait.h>
#include <sys/types.h>
#include <fcntl.h>
#include <string.h>
#include <stdio.h>

#include "executor.h"
#include "commands.h"
#include "shell.h"
#include "debug.h"
#include "strutils.h"


static void exec_err(int from_fd, const char *msg)
{
    int len = 0;
    while (msg[len]) len++;
    write(from_fd, msg, len);
}

exec_result_t exec_simple(char **argv, int in_fd, int out_fd, int from_fd)
{
    if (!argv || !argv[0]) return EXEC_EMPTY;

    pid_t pid = fork();

    if (pid < 0) {
        exec_err(from_fd, "executor: fork() failed\r\n");
        DEBUG_ERR("fork() failed for command %s", argv[0]);
        return EXEC_ERROR;
    }

    if (pid == 0) {
        /* ── Child process ── */

        /* Redirect stdin if a source fd was given */
        if (in_fd >= 0) {
            if (dup2(in_fd, STDIN_FILENO) < 0) _exit(1);
            close(in_fd);
        }

        /*
         * Redirect stdout:
         *   out_fd >= 0  → explicit redirection target (file or pipe end)
         *   out_fd == -1 → route output back to the client socket
         */
        int actual_out = (out_fd >= 0) ? out_fd : from_fd;
        if (dup2(actual_out, STDOUT_FILENO) < 0) _exit(1);
        if (dup2(actual_out, STDERR_FILENO) < 0) _exit(1);
        if (out_fd >= 0) close(out_fd);

        execvp(argv[0], argv);

        /* execvp only returns on failure */
        const char *err = "executor: command not found\r\n";
        write(STDERR_FILENO, err, 30);
        _exit(127);
    }

    /* ── Parent process ── */
    /* Close fds the parent passed down — child owns them now */
    if (in_fd  >= 0) close(in_fd);
    if (out_fd >= 0) close(out_fd);

    int status = 0;
    waitpid(pid, &status, 0);

    DEBUG_LOG("command '%s' exited with status %d", argv[0], WEXITSTATUS(status));
    return EXEC_OK;
}

exec_result_t exec_pipeline(char **cmds, int n_cmds, int from_fd)
{
    int fd_in = -1;   /* -1 means "use default stdin", same as their fd_in=0 */

    for (int i = 0; i < n_cmds; i++) {
    char *trimmed = str_trim(cmds[i]);

    /* First tokenise on whitespace */
    char *tokens[MAX_ARGS];
    int n_tokens = str_tokenise(trimmed, tokens, MAX_ARGS);

    /* Then separate redirections from real argv */
    char *argv[MAX_ARGS];
    int argc   = 0;
    int out_fd = -1;   /* explicit file redirection for this stage */
    int in_fd_file = -1;

    for (int j = 0; j < n_tokens; j++) {
        if (strcmp(tokens[j], ">") == 0 && j + 1 < n_tokens) {
            j++;
            out_fd = open(tokens[j], O_WRONLY | O_CREAT | O_TRUNC, 0644);
            if (out_fd < 0) {
                exec_err(from_fd, "executor: cannot open output file\r\n");
                return EXEC_ERROR;
            }
        } else if (strcmp(tokens[j], "<") == 0 && j + 1 < n_tokens) {
            j++;
            in_fd_file = open(tokens[j], O_RDONLY);
            if (in_fd_file < 0) {
                exec_err(from_fd, "executor: cannot open input file\r\n");
                return EXEC_ERROR;
            }
        } else {
            argv[argc++] = tokens[j];
        }
    }
    argv[argc] = NULL;
    if (argc == 0) continue;

    int fd[2];
    int has_next = (i < n_cmds - 1);
    if (has_next && pipe(fd) < 0) {
        exec_err(from_fd, "executor: pipe() failed\r\n");
        return EXEC_ERROR;
    }

    pid_t pid = fork();
    if (pid == 0) {
        /* stdin: file redirect beats pipe */
        if (in_fd_file >= 0)
            dup2(in_fd_file, STDIN_FILENO);
        else if (fd_in >= 0)
            dup2(fd_in, STDIN_FILENO);

        /* stdout: file redirect beats pipe beats socket */
        if (out_fd >= 0) {
            dup2(out_fd, STDOUT_FILENO);
        } else if (has_next) {
            dup2(fd[1], STDOUT_FILENO);
        } else {
            int actual_out = (from_fd == STDIN_FILENO)
                             ? STDOUT_FILENO : from_fd;
            dup2(actual_out, STDOUT_FILENO);
            dup2(actual_out, STDERR_FILENO);
        }

        /* Close everything in child */
        if (fd_in >= 0)    close(fd_in);
        if (in_fd_file >= 0) close(in_fd_file);
        if (out_fd >= 0)   close(out_fd);
        if (has_next) { close(fd[0]); close(fd[1]); }

        execvp(argv[0], argv);
        _exit(127);
    }

    /* Parent cleanup */
    if (fd_in >= 0)      close(fd_in);
    if (in_fd_file >= 0) close(in_fd_file);
    if (out_fd >= 0)     close(out_fd);
    if (has_next) {
        close(fd[1]);
        fd_in = fd[0];
    } else {
        fd_in = -1;
    }

    wait(NULL);
}
    return EXEC_OK;
}

/* ─────────────────────────────────────────────────────────────
 * exec_single()
 *
 * Processes one command segment (no ';').
 * Splits on '|' first — if more than one piece exists, hands
 * off to exec_pipeline(). Otherwise handles < and > redirections
 * and calls exec_simple() directly.
 * ───────────────────────────────────────────────────────────── */

exec_result_t exec_single(char *segment, int from_fd, server_t *srv)
{
    (void)srv;

    char *pipe_parts[MAX_ARGS];
    int n_pipes = str_tokenise_by(segment, '|', pipe_parts, MAX_ARGS);

    /* ── Pipeline path ── */
    if (n_pipes > 1) {
        DEBUG_LOG("pipeline with %d stages detected", n_pipes);
        return exec_pipeline(pipe_parts, n_pipes, from_fd);
    }

    /* ── Single command — parse < and > redirections ── */
    char *argv[MAX_ARGS];
    int   argc    = 0;
    int   in_fd   = -1;
    int   out_fd  = -1;
    char  err_buf[128];

    /* Tokenise on whitespace first */
    char *tokens[MAX_ARGS];
    int n_tokens = str_tokenise(segment, tokens, MAX_ARGS);

    int i = 0;
    while (i < n_tokens) {
        if (str_equals(tokens[i], "<")) {
            /* Next token is the input filename */
            i++;
            if (i >= n_tokens) {
                exec_err(from_fd, "executor: expected filename after '<'\r\n");
                return EXEC_ERROR;
            }
            in_fd = open(tokens[i], O_RDONLY);
            if (in_fd < 0) {
                snprintf(err_buf, sizeof(err_buf),
                         "executor: cannot open '%s' for reading\r\n", tokens[i]);
                exec_err(from_fd, err_buf);
                return EXEC_ERROR;
            }
            DEBUG_LOG("stdin redirected from '%s' (fd %d)", tokens[i], in_fd);

        } else if (str_equals(tokens[i], ">")) {
            /* Next token is the output filename */
            i++;
            if (i >= n_tokens) {
                exec_err(from_fd, "executor: expected filename after '>'\r\n");
                return EXEC_ERROR;
            }
            out_fd = open(tokens[i],
                          O_WRONLY | O_CREAT | O_TRUNC,
                          0644);
            if (out_fd < 0) {
                snprintf(err_buf, sizeof(err_buf),
                         "executor: cannot open '%s' for writing\r\n", tokens[i]);
                exec_err(from_fd, err_buf);
                return EXEC_ERROR;
            }
            DEBUG_LOG("stdout redirected to '%s' (fd %d)", tokens[i], out_fd);

        } else {
            /* Regular argument */
            argv[argc++] = tokens[i];
        }
        i++;
    }

    argv[argc] = (char *)0;  /* null-terminate for execvp */

    if (argc == 0) return EXEC_EMPTY;

    return exec_simple(argv, in_fd, out_fd, from_fd);
}

/* ─────────────────────────────────────────────────────────────
 * executor_run()
 *
 * Top-level entry point called by the server loop for every
 * line of input received from a client.
 */

exec_result_t executor_run(char *line, int from_fd, server_t *srv)
{
    /* ── Pre-process the raw line ── */
    str_strip_comment(line);
    str_trim(line);

    /* Empty or comment-only line */
    if (line[0] == '\0') return EXEC_EMPTY;

    /* Line continuation — not yet handled (requires multi-line
     * input buffering in server.c). Strip the backslash for now. */
    str_has_continuation(line);

    DEBUG_LOG("executing line: '%s' from fd %d", line, from_fd);

    /* ── Split on ';' ── */
    char *segments[MAX_ARGS];
    int n_segs = str_tokenise_by(line, ';', segments, MAX_ARGS);

    exec_result_t overall = EXEC_EMPTY;

    for (int i = 0; i < n_segs; i++) {
        char *seg = str_trim(segments[i]);
        if (!seg || seg[0] == '\0') continue;

        /* Try internal commands first */
        cmd_result_t cr = cmd_dispatch(seg, from_fd, srv);

        exec_result_t r;
        switch (cr) {
            case CMD_OK:        r = EXEC_OK;   break;
            case CMD_QUIT:      r = EXEC_QUIT; break;
            case CMD_HALT:      r = EXEC_HALT; break;
            case CMD_ERROR:     r = EXEC_ERROR; break;
            case CMD_NOT_FOUND:
                /* Not an internal command — execute externally */
                r = exec_single(seg, from_fd, srv);
                break;
            default:            r = EXEC_ERROR; break;
        }

        /* Escalate to most significant result */
        if (r > overall) overall = r;

        /* Stop processing further segments on halt or quit */
        if (overall == EXEC_HALT || overall == EXEC_QUIT) break;
    }

    return overall;
}
