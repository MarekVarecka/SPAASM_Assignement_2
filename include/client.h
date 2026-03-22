/*
 * client.h
 *
 * Declarations for client mode (-c flag).
 * In client mode the program connects to a running server
 * instance via TCP socket and acts as a transparent relay:
 *
 *   stdin  ──► socket ──► server (commands go in)
 *   socket ──► stdout     (server responses come out)
 *
 * Both directions are monitored simultaneously via select()
 * so the client can receive server output (prompt, command
 * results) while still accepting new input from the user.
 *
 * Platform: Intel x86-64 / Linux
 * Author:   [Your Name]
 */

#ifndef CLIENT_H
#define CLIENT_H

/*
 * client_connect()
 * Establishes a TCP connection to the server at the given
 * host/port. Returns the connected socket fd on success,
 * -1 on failure.
 *
 * Parameters:
 *   host — IPv4 address string e.g. "127.0.0.1"
 *   port — TCP port number
 */
int client_connect(const char *host, int port);

/*
 * client_run()
 * Enters the relay loop on an already-connected socket fd.
 * Uses select() to monitor both stdin and the socket,
 * forwarding data in both directions until:
 *   - The user types "quit" or sends EOF (Ctrl+D)
 *   - The server closes the connection
 *   - A read/write error occurs
 *
 * Parameters:
 *   sock_fd — connected socket returned by client_connect()
 */
void client_run(int sock_fd);

#endif /* CLIENT_H */
