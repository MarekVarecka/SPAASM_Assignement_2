/*
 * client.c
 *
 * Client mode implementation (-c flag).
 *
 * Connects to the shell server via TCP
 *
 * select() monitors both stdin and the socket each iteration
 * so neither direction blocks the other.
 *
 * Platform: Intel x86-64 / Linux
 * Author:   Marek Varečka
 */

#include <sys/types.h>
#include <sys/socket.h>
#include <sys/select.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <string.h>
#include <stdio.h>

#include "client.h"
#include "debug.h"
#include "shell.h"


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
                write(STDOUT_FILENO, msg, strlen(msg));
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
                write(sock_fd, quit_cmd, strlen(quit_cmd));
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
