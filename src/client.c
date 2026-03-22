/*
 * client.c
 *
 * Client mode implementation (-c flag).
 *
 * Connects to the shell server via TCP and enters a
 * bidirectional relay loop:
 *
 *   ┌──────────┐   stdin    ┌────────┐   TCP socket  ┌────────┐
 *   │  user    │ ─────────► │ client │ ────────────► │ server │
 *   │ terminal │ ◄───────── │        │ ◄──────────── │        │
 *   └──────────┘   stdout   └────────┘               └────────┘
 *
 * select() monitors both stdin and the socket each iteration
 * so neither direction blocks the other.
 *
 * Platform: Intel x86-64 / Linux
 * Author:   [Your Name]
 */

#include <sys/types.h>
#include <sys/socket.h>    /* socket, connect              */
#include <sys/select.h>    /* select, fd_set               */
#include <netinet/in.h>    /* sockaddr_in, htons           */
#include <arpa/inet.h>     /* inet_addr                    */
#include <unistd.h>        /* close, STDIN_FILENO          */
#include <string.h>        /* memset                       */
#include <stdio.h>         /* snprintf                     */

#include "client.h"
#include "debug.h"
#include "shell.h"         /* INPUT_BUF_SIZE               */

/* ─────────────────────────────────────────────────────────────
 * client_connect()
 *
 * Creates a TCP socket and connects it to host:port.
 * Uses inet_addr() for IPv4 address parsing — this is
 * address conversion, not system info gathering, so it
 * does not conflict with task 6 requirements.
 * ───────────────────────────────────────────────────────────── */

int client_connect(const char *host, int port)
{
    int sock_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (sock_fd < 0) {
        DEBUG_ERR("socket() failed");
        return -1;
    }

    struct sockaddr_in srv_addr;
    memset(&srv_addr, 0, sizeof(srv_addr));
    srv_addr.sin_family      = AF_INET;
    srv_addr.sin_port        = htons((unsigned short)port);
    srv_addr.sin_addr.s_addr = inet_addr(host);

    if (srv_addr.sin_addr.s_addr == (unsigned int)-1) {
        DEBUG_ERR("invalid host address: %s", host);
        close(sock_fd);
        return -1;
    }

    if (connect(sock_fd, (struct sockaddr *)&srv_addr,
                sizeof(srv_addr)) < 0) {
        DEBUG_ERR("connect() failed to %s:%d", host, port);
        close(sock_fd);
        return -1;
    }

    DEBUG_LOG("connected to %s:%d on fd %d", host, port, sock_fd);
    return sock_fd;
}

/* ─────────────────────────────────────────────────────────────
 * client_run()
 *
 * Bidirectional relay loop using select():
 *
 *   Each iteration monitors two fds:
 *     STDIN_FILENO  — user typed something → send to server
 *     sock_fd       — server sent something → print to stdout
 *
 *   Loop exits when:
 *     - stdin returns 0 bytes (EOF / Ctrl+D)
 *     - socket returns 0 bytes (server closed connection)
 *     - any read/write returns an error
 * ───────────────────────────────────────────────────────────── */

void client_run(int sock_fd)
{
    char buf[INPUT_BUF_SIZE];
    int  running = 1;

    while (running) {
        fd_set read_fds;
        FD_ZERO(&read_fds);
        FD_SET(STDIN_FILENO, &read_fds);
        FD_SET(sock_fd,      &read_fds);

        int max_fd = sock_fd > STDIN_FILENO ? sock_fd : STDIN_FILENO;

        int activity = select(max_fd + 1, &read_fds, NULL, NULL, NULL);
        if (activity < 0) {
            /* Interrupted by signal — retry */
            DEBUG_ERR("select() interrupted — retrying");
            continue;
        }

        /* ── Data from server → print to stdout ── */
        if (FD_ISSET(sock_fd, &read_fds)) {
            memset(buf, 0, sizeof(buf));
            long n = read(sock_fd, buf, INPUT_BUF_SIZE - 1);

            if (n <= 0) {
                /* Server closed connection */
                const char *msg = "\nConnection closed by server.\n";
                write(STDOUT_FILENO, msg, 30);
                DEBUG_LOG("server closed connection on fd %d", sock_fd);
                running = 0;
                break;
            }

            /* Write server response directly to stdout */
            DEBUG_LOG("received %ld bytes from server", n);
            write(STDOUT_FILENO, buf, n);
        }

        /* ── Input from user stdin → send to server ── */
        if (FD_ISSET(STDIN_FILENO, &read_fds)) {
            memset(buf, 0, sizeof(buf));
            long n = read(STDIN_FILENO, buf, INPUT_BUF_SIZE - 1);

            if (n <= 0) {
                /*
                 * EOF from stdin (Ctrl+D) — send "quit" to server
                 * so it cleans up the connection gracefully rather
                 * than detecting a broken pipe.
                 */
                const char *quit_cmd = "quit\n";
                write(sock_fd, quit_cmd, 5);
                DEBUG_LOG("stdin EOF — sending quit to server");
                running = 0;
                break;
            }

            /* Forward raw input to server as-is */
            long sent = write(sock_fd, buf, (size_t)n);
            if (sent < 0) {
                DEBUG_ERR("write to server socket failed");
                running = 0;
                break;
            }

            DEBUG_LOG("sent %ld bytes to server", n);
        }
    }

    close(sock_fd);
    DEBUG_LOG("client_run() exited cleanly");
}
