/*
 * @file socket_layer.c
 * @brief socket binding for CS-202 project
 *
*/

#include "socket_layer.h"

#include "error.h"
#include "util.h"

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <sys/time.h> // for struct timeval
#include <unistd.h>
#include <string.h>
#include <stdio.h>

// ======================================================================
int get_socket(time_t t)
{
    int fd = socket(AF_INET, SOCK_DGRAM, 0);
    if (fd < 0) {
        return ERR_NETWORK;
    }

    if (t > 0) {
        struct timeval timeout;
        zero_init_var(timeout);
        timeout.tv_sec = t;
        if (setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO,
                       &timeout, sizeof(timeout)) < 0) {
            close(fd);
            return ERR_NETWORK;
        }
    }

    return fd;
}

// ======================================================================
int get_server_addr(const char *ip, uint16_t port,
                    struct sockaddr_in *p_server_addr)
{
    M_REQUIRE_NON_NULL(ip);
    M_REQUIRE_NON_NULL(p_server_addr);

    if (port == 0 || port > MAX_PORT_NUMBER) {
        return ERR_INVALID_ARGUMENT;
    }

    struct sockaddr_in server_addr;
    zero_init_var(server_addr);

    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(port);
    int ret = inet_pton(AF_INET, ip, &server_addr.sin_addr);
    if (ret <= 0) {
        return ERR_ADDRESS;
    }

    *p_server_addr = server_addr;
    return ERR_NONE;
}

// ======================================================================
int bind_server(int socket_fd, const char *ip, uint16_t port)
{
    M_REQUIRE_NON_NULL(ip);

    int err = ERR_NONE;
    struct sockaddr_in server_addr;
    zero_init_var(server_addr);

    err = get_server_addr(ip, port, &server_addr);
    if (err != ERR_NONE) {
        return err;
    }

    if (bind(socket_fd,
             (const struct sockaddr *)&server_addr,
             sizeof(server_addr)) < 0) {
        return ERR_NETWORK;
    }

    return ERR_NONE;
}

// ======================================================================
int udp_server_init(const char *ip, uint16_t port, time_t t)
{
    M_REQUIRE_NON_NULL(ip);

    int sock = get_socket(t);
    if (sock < 0) {
        return sock;
    }

    int err = bind_server(sock, ip, port);
    if (err != ERR_NONE) {
        close(sock);
        return err;
    }

    return sock;
}

// ======================================================================
ssize_t udp_read(int socket_fd, char *buf, size_t buflen,
                 struct sockaddr_in *cli_addr)
{
    M_REQUIRE_NON_NULL(cli_addr);
    M_REQUIRE_NON_NULL(buf);

    struct sockaddr_in tmp_addr;
    socklen_t addr_len = sizeof(tmp_addr);
    zero_init_var(tmp_addr);

    ssize_t n = recvfrom(socket_fd,
                         buf, buflen, 0,
                         (struct sockaddr *)&tmp_addr,
                         &addr_len);
    if (n < 0) {
        return ERR_NETWORK;
    }

    if (cli_addr != NULL) {
        *cli_addr = tmp_addr;
    }
    return n;
}


// ======================================================================
ssize_t udp_send(int socket_fd, const char *response,
                 size_t response_len,
                 const struct sockaddr_in *cli_addr)
{
    M_REQUIRE_NON_NULL(response);
    M_REQUIRE_NON_NULL(cli_addr);

    ssize_t sent = sendto(socket_fd,
                          response, response_len, 0,
                          (const struct sockaddr *)cli_addr,
                          sizeof(*cli_addr));
    if (sent < 0) {
        return ERR_NETWORK;
    }
    return sent;
}
