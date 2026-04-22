/*
 * server.c
 *
 * Server-side implementation: socket setup, select() loop,
 * connection management, and input dispatching.
 *
 * Architecture:
 *   - One listening socket accepts new TCP connections.
 *   - All active fds (listen + clients + stdin) are monitored
 *     by a single select() call each iteration.
 *   - Input lines from any fd are passed to executor_run().
 *   - The server also accepts commands from its own stdin,
 *     treating it as connection index 0 (local console).
 *
 * Platform: Intel x86-64 / Linux
 * Author:   [Your Name]
 */

#include <sys/types.h>
#include <sys/socket.h>    /* socket, bind, listen, accept  */
#include <netinet/in.h>    /* sockaddr_in                   */
#include <arpa/inet.h>     /* inet_ntoa                     */
#include <unistd.h>        /* close, read, write            */
#include <string.h>        /* memset, strncpy               */
#include <stdio.h>         /* snprintf                      */
#include <errno.h>         /* errno                         */
#include <string.h>

#include "server.h"
#include "shell.h"
#include "executor.h"
#include "prompt.h"
#include "debug.h"

/* ─────────────────────────────────────────────────────────────
 * server_add_conn()
 * ───────────────────────────────────────────────────────────── */

int server_add_conn(server_t *srv, int fd, const char *remote_addr)
{
    for (int i = 0; i < MAX_CONNECTIONS; i++) {
        if (!srv->connections[i].active) {
            srv->connections[i].fd     = fd;
            srv->connections[i].active = 1;
            srv->connections[i].last_active = time(NULL);

            /* Copy remote address string safely */
            int j = 0;
            while (j < 63 && remote_addr[j]) {
                srv->connections[i].remote_addr[j] = remote_addr[j];
                j++;
            }
            srv->connections[i].remote_addr[j] = '\0';

            FD_SET(fd, &srv->active_fds);
            if (fd > srv->max_fd) srv->max_fd = fd;
            srv->conn_count++;

            DEBUG_LOG("connection %d added: fd=%d addr=%s", i, fd, remote_addr);
            return i;
        }
    }

    DEBUG_ERR("no free connection slots (max %d)", MAX_CONNECTIONS);
    return -1;
}

/* ─────────────────────────────────────────────────────────────
 * server_remove_conn()
 * ───────────────────────────────────────────────────────────── */

void server_remove_conn(server_t *srv, int fd)
{
    for (int i = 0; i < MAX_CONNECTIONS; i++) {
        if (srv->connections[i].active && srv->connections[i].fd == fd) {
            DEBUG_LOG("removing connection %d: fd=%d addr=%s",
                      i, fd, srv->connections[i].remote_addr);

            FD_CLR(fd, &srv->active_fds);
            close(fd);

            srv->connections[i].fd     = -1;
            srv->connections[i].active =  0;
            srv->connections[i].remote_addr[0] = '\0';
            srv->conn_count--;
            return;
        }
    }
    DEBUG_ERR("server_remove_conn: fd %d not found in connections", fd);
}

/* ─────────────────────────────────────────────────────────────
 * server_init()
 *
 * Creates and binds a TCP socket, sets SO_REUSEADDR to avoid
 * "address already in use" errors on quick restarts, then
 * calls listen().
 * ───────────────────────────────────────────────────────────── */

int server_init(server_t *srv, int port)
{
    /* Zero-initialise the whole struct */
    memset(srv, 0, sizeof(server_t));
    srv->running = 1;
    srv->port    = port;
    FD_ZERO(&srv->active_fds);

    /* Mark all connection slots as free */
    for (int i = 0; i < MAX_CONNECTIONS; i++) {
        srv->connections[i].fd     = -1;
        srv->connections[i].active =  0;
    }

    /* ── Create TCP socket ── */
    srv->listen_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (srv->listen_fd < 0) {
        DEBUG_ERR("socket() failed");
        return -1;
    }

    /* ── SO_REUSEADDR: allow immediate reuse of the port ── */
    int opt = 1;
    if (setsockopt(srv->listen_fd, SOL_SOCKET, SO_REUSEADDR,
                   &opt, sizeof(opt)) < 0) {
        DEBUG_ERR("setsockopt(SO_REUSEADDR) failed");
        close(srv->listen_fd);
        return -1;
    }

    /* ── Bind to all interfaces on the given port ── */
    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family      = AF_INET;
    addr.sin_port        = htons((unsigned short)port);
    addr.sin_addr.s_addr = INADDR_ANY;

    if (bind(srv->listen_fd, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        DEBUG_ERR("bind() failed on port %d", port);
        close(srv->listen_fd);
        return -1;
    }

    /* ── Start listening ── */
    if (listen(srv->listen_fd, MAX_CONNECTIONS) < 0) {
        DEBUG_ERR("listen() failed");
        close(srv->listen_fd);
        return -1;
    }

    /* Add listen_fd and stdin to the master fd_set */
    FD_SET(srv->listen_fd, &srv->active_fds);
    FD_SET(STDIN_FILENO,   &srv->active_fds);
    srv->max_fd = srv->listen_fd;

    DEBUG_LOG("server listening on port %d (fd %d)", port, srv->listen_fd);
    return 0;
}

/* ─────────────────────────────────────────────────────────────
 * handle_new_connection()
 *
 * Accepts a pending connection on listen_fd, formats the
 * remote address string, registers it in conn table, and
 * sends the initial prompt.
 * ───────────────────────────────────────────────────────────── */

static void handle_new_connection(server_t *srv)
{
    struct sockaddr_in client_addr;
    socklen_t addr_len = sizeof(client_addr);

    int client_fd = accept(srv->listen_fd,
                           (struct sockaddr *)&client_addr,
                           &addr_len);
    if (client_fd < 0) {
        DEBUG_ERR("accept() failed");
        return;
    }

    /* Format "IP:port" string for display */
    char remote[64];
    snprintf(remote, sizeof(remote), "%s:%d",
             inet_ntoa(client_addr.sin_addr),
             ntohs(client_addr.sin_port));

    int slot = server_add_conn(srv, client_fd, remote);
    if (slot < 0) {
        /* No free slots — reject the connection */
        const char *msg = "Server full. Try again later.\r\n";
        write(client_fd, msg, 31);
        close(client_fd);
        DEBUG_ERR("rejected connection from %s (no free slots)", remote);
        return;
    }

    DEBUG_LOG("new connection from %s assigned slot %d (fd %d)",
              remote, slot, client_fd);

    /* Send welcome banner and first prompt */
    const char *banner = "SPaASM Shell. Type 'help' for usage.\r\n";
    write(client_fd, banner, 38);
    prompt_show(client_fd);
}

/* ─────────────────────────────────────────────────────────────
 * handle_client_input()
 *
 * Reads one line of input from a client fd, null-terminates it,
 * strips trailing \r\n, and passes it to executor_run().
 * Handles the return value to decide whether to close the
 * connection or keep it alive.
 * ───────────────────────────────────────────────────────────── */

static void handle_client_input(server_t *srv, int fd)
{
    char buf[INPUT_BUF_SIZE];
    memset(buf, 0, sizeof(buf));

    long n = read(fd, buf, INPUT_BUF_SIZE - 1);

    if (n <= 0) {
        /* Client disconnected or read error */
        DEBUG_LOG("fd %d disconnected (read returned %ld)", fd, n);
        server_remove_conn(srv, fd);
        return;
    }

    for (int i = 0; i < MAX_CONNECTIONS; i++) {
    if (srv->connections[i].active && srv->connections[i].fd == fd) {
        srv->connections[i].last_active = time(NULL);
        break;
    }
}

    /* Strip trailing \r and \n */
    int len = (int)n;
    while (len > 0 && (buf[len-1] == '\r' || buf[len-1] == '\n')) {
        buf[--len] = '\0';
    }

    DEBUG_LOG("fd %d sent: '%s'", fd, buf);

    /* Dispatch to executor */
    exec_result_t result = executor_run(buf, fd, srv);

    switch (result) {
        case EXEC_HALT:
            /* halt: server_run() loop will exit on next check */
            DEBUG_LOG("halt command from fd %d", fd);
            break;

        case EXEC_QUIT:
            /* quit: close just this connection */
            DEBUG_LOG("quit command from fd %d", fd);
            server_remove_conn(srv, fd);
            break;

        case EXEC_OK:
        case EXEC_EMPTY:
        case EXEC_ERROR:
        default:
            /* Connection stays alive — send next prompt */
            if (fd != STDIN_FILENO)
                prompt_show(fd);
            break;
    }
}

/* ─────────────────────────────────────────────────────────────
 * server_run()
 *
 * Main event loop. Uses select() to monitor:
 *   - srv->listen_fd   for new incoming connections
 *   - STDIN_FILENO     for local console input
 *   - all client fds   for incoming commands
 *
 * Rebuilds the read_fds set from active_fds each iteration
 * because select() modifies the set in-place.
 * ───────────────────────────────────────────────────────────── */

#include <time.h>   /* add at top of server.c */
#include "config.h" /* add at top of server.c */

void server_run(server_t *srv) {
    prompt_show(STDOUT_FILENO);

    while (srv->running) {
        fd_set read_fds = srv->active_fds;

        /* Use a 1-second wakeup so we can check inactivity */
        struct timeval tv;
        tv.tv_sec  = 1;
        tv.tv_usec = 0;

        int activity = select(srv->max_fd + 1, &read_fds, NULL, NULL,
                              (g_config.timeout > 0) ? &tv : NULL);

        if (activity < 0) {
            DEBUG_ERR("select() returned error — retrying");
            continue;
        }

        /* ── Inactivity timeout check (task 11) ── */
        if (g_config.timeout > 0) {
            time_t now = time(NULL);
            for (int i = 0; i < MAX_CONNECTIONS; i++) {
                conn_t *c = &srv->connections[i];
                if (!c->active || c->fd == STDIN_FILENO) continue;
                if (difftime(now, c->last_active) >= g_config.timeout) {
                    DEBUG_LOG("timeout: closing fd %d (idle %ds)",
                              c->fd, g_config.timeout);
                    write(c->fd,
                          "Connection closed due to inactivity.\r\n", 38);
                    server_remove_conn(srv, c->fd);
                }
            }
        }

        if (activity == 0) continue; /* pure timeout tick, no I/O */

        /* ── New connection ── */
        if (FD_ISSET(srv->listen_fd, &read_fds))
            handle_new_connection(srv);

        /* ── Stdin ── */
        if (FD_ISSET(STDIN_FILENO, &read_fds)) {
            handle_client_input(srv, STDIN_FILENO);
            if (srv->running) prompt_show(STDOUT_FILENO);
        }

        /* ── Client fds ── */
        for (int i = 0; i < MAX_CONNECTIONS; i++) {
            conn_t *c = &srv->connections[i];
            if (c->active && FD_ISSET(c->fd, &read_fds)) {
                int fd = c->fd;
                handle_client_input(srv, fd);
                if (!srv->running) break;
            }
        }

        /* Rebuild max_fd */
        srv->max_fd = srv->listen_fd;
        for (int i = 0; i < MAX_CONNECTIONS; i++) {
            if (srv->connections[i].active &&
                srv->connections[i].fd > srv->max_fd)
                srv->max_fd = srv->connections[i].fd;
        }
    }

    DEBUG_LOG("server_run() exiting — running flag cleared");
}

/* ─────────────────────────────────────────────────────────────
 * server_cleanup()
 *
 * Graceful shutdown: notify all connected clients, close their
 * fds, then close the listening socket.
 * ───────────────────────────────────────────────────────────── */

void server_cleanup(server_t *srv)
{
    const char *bye = "Server is shutting down. Goodbye.\n";
    int bye_len = (int)strlen(bye);

    for (int i = 0; i < MAX_CONNECTIONS; i++) {
        if (srv->connections[i].active) {
            int fd = srv->connections[i].fd;
            write(fd, bye, bye_len);
            close(fd);
            srv->connections[i].fd     = -1;
            srv->connections[i].active =  0;
            DEBUG_LOG("closed connection %d (fd %d)",
                      i, fd);
        }
    }

    close(srv->listen_fd);
    DEBUG_LOG("listening socket %d closed", srv->listen_fd);
}

