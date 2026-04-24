/*
 * server.h
 *
 * Declarations for the server-side socket management.
 * The server binds a TCP socket on the specified port,
 * then enters a select() loop accepting and serving
 * multiple simultaneous client connections.
 *
 * Connection tracking uses the conn_t array defined in shell.h.
 * The select() master fd_set is rebuilt each iteration from
 * the active connections list.
 *
 * Platform: Intel x86-64 / Linux
 * Author:   Marek Varečka
 */

#ifndef SERVER_H
#define SERVER_H

#include "shell.h"

/*
 * server_init()
 * Initialises the server_t struct, binds the TCP socket
 * on the given port, and starts listening.
 * Returns 0 on success, -1 on failure.
 */
int server_init(server_t *srv, int port);

/*
 * server_run()
 * Enters the main select() loop. Blocks until srv->running == 0.
 * Accepts new connections, reads input from existing ones,
 * dispatches each line to executor_run(), and manages
 * connection lifecycle (add, remove, abort).
 */
void server_run(server_t *srv);

/*
 * server_cleanup()
 * Closes all active connections and the listening socket.
 * Called after server_run() returns.
 */
void server_cleanup(server_t *srv);

/*
 * server_add_conn()
 * Registers a new client fd in the first free slot of
 * srv->connections[]. Updates srv->active_fds and srv->max_fd.
 * Returns the slot index on success, -1 if no slots are free.
 */
int server_add_conn(server_t *srv, int fd, const char *remote_addr);

/*
 * server_remove_conn()
 * Closes fd, removes it from srv->active_fds, and marks
 * the slot in srv->connections[] as free.
 * Safe to call with an already-closed fd (checks active flag).
 */
void server_remove_conn(server_t *srv, int fd);

#endif /* SERVER_H */
