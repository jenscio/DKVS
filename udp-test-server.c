// udp-test-server.c
#include "socket_layer.h"
#include "error.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <unistd.h>

int main(void) {
    int sock = udp_server_init(CS202_DEFAULT_IP, CS202_DEFAULT_PORT, 0);
    if (sock < 0) {
        perror("udp_server_init");
        return EXIT_FAILURE;
    }
    printf("Server listening on %s:%d\n", CS202_DEFAULT_IP, CS202_DEFAULT_PORT);

    while (1) {
        char buf[64];
        struct sockaddr_in cli_addr;
        ssize_t n = udp_read(sock, buf, sizeof(buf), &cli_addr);
        if (n < 0) {
            perror("recvfrom");
            break;
        }
        size_t len = (size_t)n < sizeof(buf) ? (size_t)n : sizeof(buf)-1;
        buf[len] = '\0';
        unsigned int value = (unsigned int)atoi(buf);
        printf("Received message from %s:%d: %u\n",
               inet_ntoa(cli_addr.sin_addr), ntohs(cli_addr.sin_port), value);
        unsigned int reply = value + 1;
        char resp[64];
        int resp_len = snprintf(resp, sizeof(resp), "%u", reply);
        printf("Sending message to %s:%d: %u\n",
               inet_ntoa(cli_addr.sin_addr), ntohs(cli_addr.sin_port), reply);
        fflush(stdout);
        ssize_t sent = udp_send(sock, resp, (size_t)resp_len, &cli_addr);
        if (sent < 0) {
            perror("sendto");
            break;
        }
    }
    close(sock);
    return EXIT_SUCCESS;
}

