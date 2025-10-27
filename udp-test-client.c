// udp-test-client.c
#include "socket_layer.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <unistd.h>
#include "error.h"

int main(void) {
    int sock = get_socket(5);
    if (sock < 0) {
        perror("get_socket");
        return EXIT_FAILURE;
    }
    struct sockaddr_in serv_addr;
    int err = get_server_addr(CS202_DEFAULT_IP, CS202_DEFAULT_PORT, &serv_addr);
    if (err != ERR_NONE) {
        fprintf(stderr, "Invalid server address (error %d)\n", err);
        return EXIT_FAILURE;
    }
    unsigned int value;
    printf("What int value do you want to send? ");
    fflush(stdout);
    if (scanf("%u", &value) != 1) {
        fprintf(stderr, "Invalid input\n");
        close(sock);
        return EXIT_FAILURE;
    }
    char msg[64];
    int msg_len = snprintf(msg, sizeof(msg), "%u", value);
    printf("Sending message to %s:%d: %u\n",
           CS202_DEFAULT_IP, CS202_DEFAULT_PORT, value);
    fflush(stdout);
    ssize_t sent = udp_send(sock, msg, (size_t)msg_len, &serv_addr);
    if (sent < 0) {
        perror("sendto");
        close(sock);
        return EXIT_FAILURE;
    }
    char buf[64];
    struct sockaddr_in from;
    ssize_t n = udp_read(sock, buf, sizeof(buf), &from);
    if (n < 0) {
        perror("recvfrom");
        close(sock);
        return EXIT_FAILURE;
    }
    size_t rlen = (size_t)n < sizeof(buf) ? (size_t)n : sizeof(buf)-1;
    buf[rlen] = '\0';
    printf("Received response: %s\n", buf);
    close(sock);
    return EXIT_SUCCESS;
}
