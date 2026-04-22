/*
 * shell.h
 *
 * Central header for shared types, constants, and configuration.
 * Included by virtually every other translation unit in the project.
 *
 * Platform: Intel x86-64 / Linux
 * Author:   Marek Varečka
 */

#ifndef SHELL_H
#define SHELL_H

#include <sys/select.h>    /* fd_set */
#include <time.h>         /* time_t */

/* ── Build-time constants ──────────────────────────────────── */

#define SHELL_VERSION       "1.0"
#define SHELL_AUTHOR        "Marek Varečka"
#define SHELL_PURPOSE       "Interactive client-server shell (SPaASM zadanie 2)"

#define MAX_CONNECTIONS     16      /* max simultaneous client connections  */
#define INPUT_BUF_SIZE      1024    /* max length of a single input line     */
#define MAX_ARGS            64      /* max arguments per command             */
#define DEFAULT_PORT        8080    /* default TCP port if -p not given      */

/* ── Connection record ─────────────────────────────────────── */

/*
 * conn_t
 * Represents one active client connection tracked by the server.
 * Index in the connections[] array acts as the connection ID
 * used by the `abort n` command (optional task 4).
 */
typedef struct {
    int  fd;                        /* socket file descriptor, -1 = free slot */
    char remote_addr[64];           /* human-readable IP:port or "local"       */
    int  active;                    /* 1 if slot is occupied, 0 if free        */
    time_t last_active;             /* timestamp of last activity for timeout   */
} conn_t;

/* ── Server state ──────────────────────────────────────────── */

/*
 * server_t
 * Global server state passed between server.c functions.
 * Holds the listening socket, all active connections, and
 * the fd_set used by select().
 */
typedef struct {
    int      listen_fd;                     /* bound listening socket          */
    int      port;                          /* port we are listening on        */
    conn_t   connections[MAX_CONNECTIONS];  /* tracked client connections      */
    int      conn_count;                    /* number of active connections    */
    fd_set   active_fds;                    /* master fd set for select()      */
    int      max_fd;                        /* highest fd in active_fds        */
    int      running;                       /* 0 = halt requested              */
} server_t;

/* ── Shell mode ────────────────────────────────────────────── */

/*
 * shell_mode_t
 * Set by argument parsing in main() to determine behaviour.
 */
typedef enum {
    MODE_SERVER = 0,    /* default: -s or no arguments */
    MODE_CLIENT = 1     /* -c: connect to server and relay stdin */
} shell_mode_t;

/* ── Global server pointer ─────────────────────────────────── */

/*
 * Declared extern so commands.c can call halt/abort without
 * needing to pass the server struct through every call chain.
 * Defined in main.c.
 */
extern server_t *g_server;

#endif /* SHELL_H */
