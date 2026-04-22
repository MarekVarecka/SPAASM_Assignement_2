/*
 * main.c
 *
 * Entry point for the SPaASM interactive shell.
 * Parses command-line arguments and dispatches to either
 * server or client mode.
 *
 * Supported flags:
 *   (no args) / -s     server mode (default)
 *   -c                 client mode — connect to server
 *   -p <port>          TCP port to listen on or connect to
 *   -h                 print help and exit
 *   -v                 enable verbose debug output to stderr
 *
 * Platform: Intel x86-64 / Linux
 * Author:   [Your Name]
 */

#include <stdio.h>      /* fprintf, stderr          */
#include <stdlib.h>     /* atoi, exit               */
#include <string.h>     /* strcmp                   */
#include <unistd.h>     /* STDOUT_FILENO            */

#include "shell.h"
#include "server.h"
#include "client.h"
#include "commands.h"
#include "debug.h"
#include "config.h"

/* ─────────────────────────────────────────────────────────────
 * Global server pointer — declared extern in shell.h,
 * used by commands.c to access server state without passing
 * it through every call chain.
 * ───────────────────────────────────────────────────────────── */

server_t *g_server = (server_t *)0;

/* ─────────────────────────────────────────────────────────────
 * print_usage()
 *
 * Prints a concise usage summary to stdout.
 * Called when -h is passed or when invalid args are given.
 * Uses asm_write so it is consistent with the rest of the
 * codebase — no printf for user-facing output.
 * ───────────────────────────────────────────────────────────── */

static void print_usage(void)
{
    cmd_help(STDOUT_FILENO);
}

/* ─────────────────────────────────────────────────────────────
 * parse_args()
 *
 * Iterates argv manually — no getopt() — to stay close to
 * the system programming spirit of the assignment.
 *
 * Populates:
 *   *mode     — MODE_SERVER or MODE_CLIENT
 *   *port     — TCP port (default DEFAULT_PORT)
 *   *verbose  — 1 if -v was given, 0 otherwise
 *   *host     — pointer into argv for -c target host
 *               (defaults to "127.0.0.1" if not specified)
 *
 * Returns 0 on success, -1 on argument error.
 * ───────────────────────────────────────────────────────────── */

static int parse_args(int argc, char *argv[],
                      shell_mode_t *mode,
                      int          *port,
                      const char **config_path,
                      int          *verbose,
                      int          *timeout,
                      const char  **host)
{
    /* Defaults */
    *mode    = MODE_SERVER;
    *port    = DEFAULT_PORT;
    *config_path = NULL;
    *verbose = 0;
    *timeout = 0;
    *host    = "127.0.0.1";

    for (int i = 1; i < argc; i++) {

        /* ── Help ── */
        if (strcmp(argv[i], "-h") == 0) {
            print_usage();
            exit(0);
        }

        /* ── Config ── */
        else if (strcmp(argv[i], "-k") == 0) {
            if (i + 1 >= argc) {
                fprintf(stderr, "error: -k requires a config file path\n");
                return -1;
            }
        i++;
        *config_path = argv[i];
        DEBUG_LOG("config path set to %s", *config_path);
        }

        /* ── Server mode (explicit) ── */
        else if (strcmp(argv[i], "-s") == 0) {
            *mode = MODE_SERVER;
            DEBUG_LOG("mode set to SERVER via -s");
        }

        /* ── Client mode ── */
        else if (strcmp(argv[i], "-c") == 0) {
            *mode = MODE_CLIENT;
            DEBUG_LOG("mode set to CLIENT via -c");
        }

        /* ── Port ── */
        else if (strcmp(argv[i], "-p") == 0) {
            if (i + 1 >= argc) {
                fprintf(stderr, "error: -p requires a port number\n");
                return -1;
            }
            i++;
            *port = atoi(argv[i]);
            if (*port <= 0 || *port > 65535) {
                fprintf(stderr, "error: invalid port '%s'\n", argv[i]);
                return -1;
            }
            DEBUG_LOG("port set to %d", *port);
        }

        /* ── Host (client target address) ── */
        else if (strcmp(argv[i], "-i") == 0) {
            if (i + 1 >= argc) {
                fprintf(stderr, "error: -i requires an IP address\n");
                return -1;
            }
            i++;
            *host = argv[i];
            DEBUG_LOG("host set to %s", *host);
        }

        /* ── Verbose / debug output [task 13] ── */
        else if (strcmp(argv[i], "-v") == 0) {
            *verbose = 1;
            /* debug_init() called below after all args parsed */
        }

        /* ── Timeout [task 12] ── */
        else if (strcmp(argv[i], "-t") == 0) {
            if (i + 1 >= argc) {
                fprintf(stderr, "error: -t requires a number of seconds\n");
                return -1;
            }
            i++;
            *timeout = atoi(argv[i]);
            if (*timeout < 0) {
                fprintf(stderr, "error: timeout must be >= 0\n");
                return -1;
            }
            DEBUG_LOG("timeout set to %d seconds via -t", *timeout);
        }

        /* ── Unknown flag ── */
        else {
            fprintf(stderr, "error: unknown argument '%s'\n", argv[i]);
            fprintf(stderr, "       run with -h for usage\n");
            return -1;
        }
    }

    return 0;
}

/* ─────────────────────────────────────────────────────────────
 * run_server()
 *
 * Initialises the server, registers the global pointer,
 * enters the event loop, then cleans up on exit.
 * ───────────────────────────────────────────────────────────── */

static int run_server(int port)
{
    static server_t srv;   /* static: lives in BSS, not stack */

    if (server_init(&srv, port) < 0) {
        fprintf(stderr, "error: failed to start server on port %d\n", port);
        return 1;
    }

    /* Expose globally so commands.c (abort, halt) can reach it */
    g_server = &srv;

    DEBUG_LOG("entering server_run() on port %d", port);

    /* Print startup message to local console via asm_write */
    char start_msg[64];
    snprintf(start_msg, sizeof(start_msg),
             "Shell server started on port %d\r\n", port);
    write(STDOUT_FILENO, start_msg, strlen(start_msg));

    server_run(&srv);

    /* server_run() returned — srv.running was set to 0 by halt */
    server_cleanup(&srv);

    write(STDOUT_FILENO, "Server stopped.\r\n", 17);
    DEBUG_LOG("server shut down cleanly");
    return 0;
}

/* ─────────────────────────────────────────────────────────────
 * run_client()
 *
 * Connects to the server and enters the relay loop.
 * ───────────────────────────────────────────────────────────── */

static int run_client(const char *host, int port)
{
    char conn_msg[128];
    snprintf(conn_msg, sizeof(conn_msg),
             "Connecting to %s:%d ...\r\n", host, port);
    write(STDOUT_FILENO, conn_msg, strlen(conn_msg));

    int sock_fd = client_connect(host, port);
    if (sock_fd < 0) {
        fprintf(stderr, "error: could not connect to %s:%d\n", host, port);
        return 1;
    }

    DEBUG_LOG("client connected, entering relay loop");
    client_run(sock_fd);

    return 0;
}

int main(int argc, char *argv[]) {

    shell_mode_t mode;
    int          port;
    int          verbose;
    const char  *host;
    int         timeout;
    const char  *config_path = NULL;

    /* Parse all command-line arguments */
    if (parse_args(argc, argv, &mode, &port, &config_path, &verbose, &timeout, &host) < 0) {
        return 1;
    }



    /* Initialise debug/verbose flag [task 13] — must be done
    * before any DEBUG_LOG calls in server/client code */
    debug_init(verbose);

    config_load(config_path);

    /* ── Timeout priority: -t flag > env var > config file ── */
    if (timeout > 0) {
        /* -t flag wins over everything */
        g_config.timeout = timeout;
        DEBUG_LOG("timeout overridden by -t flag: %d seconds", timeout);
    } else {
        /* Check environment variable SHELL_TIMEOUT [task 12] */
        const char *env_t = getenv("SHELL_TIMEOUT");
        if (env_t && atoi(env_t) > 0) {
            g_config.timeout = atoi(env_t);
            DEBUG_LOG("timeout set from SHELL_TIMEOUT env: %d seconds",
                      g_config.timeout);
        }
        /* else: g_config.timeout already set by config_load() */
    }

    DEBUG_LOG("startup: mode=%s port=%d verbose=%d host=%s timeout=%d",
              mode == MODE_SERVER ? "server" : "client",
              port, verbose, host, timeout);

    /* Dispatch to the appropriate mode */
    switch (mode) {
        case MODE_SERVER:
            return run_server(port);

        case MODE_CLIENT:
            return run_client(host, port);

        default:
            fprintf(stderr, "error: unknown mode\n");
            return 1;
    }
}
