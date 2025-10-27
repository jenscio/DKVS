#include "node.h"

#include <stdio.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include "config.h"
#include "error.h"
#include "hashtable.h"
#include "socket_layer.h"
#include "ring.h"
#include "node_list.h"
#include <errno.h>
#include <stdbool.h>
#include <unistd.h>
#include <stdlib.h>

// ======================================================================
static void print_sockaddr_in(const struct sockaddr_in* addr_s)
{
    printf("%s:%d", inet_ntoa(addr_s->sin_addr),
           ntohs(addr_s->sin_port)
          );
}

// ======================================================================
static void print_server(const char*   prefix,
                         const node_t* node,
                         const char*   suffix
                        )
{
    if (prefix) fputs(prefix, stdout);
    print_sockaddr_in(&node->addr_s);
    if (suffix) fputs(suffix, stdout);
}

// ======================================================================
int main(void)
{
    int err;

    ring_t ring;
    err = ring_init(&ring);
    if (err != ERR_NONE) {
        fprintf(stderr, "ERROR: %s\n", ERR_MSG(err));
        return err;
    }

    printf("Ring nodes:\n");
    node_list_print(&ring);
    printf("\n");

    int sock = get_socket(1);
    if (sock < 0) {
        fprintf(stderr, "ERROR: cannot open UDP socket (%d)\n", sock);
        ring_free(&ring);
        return ERR_NETWORK;
    }

    Htable_t *seen = Htable_construct(ring.size);
    if (!seen) {
        close(sock);
        ring_free(&ring);
        return ERR_OUT_OF_MEMORY;
    }

    for (size_t i = 0; i < ring.size; ++i) {
        const node_t *node = &ring.nodes[i];
        const struct sockaddr_in *addr = &node->addr_s;
        char key[64];
        snprintf(key, sizeof(key), "%s:%d",
                 inet_ntoa(addr->sin_addr), ntohs(addr->sin_port));

        dkvs_value_t prev_id_str = Htable_get_value(seen, key);
        if (prev_id_str) {
            int prev_id = atoi(prev_id_str);
            printf("%s: node %zu has same server as node %d\n", key, i, prev_id);
            free(prev_id_str);
            continue;
        }
        char node_id_string[16];
        snprintf(node_id_string, sizeof(node_id_string), "%zu", i);
        Htable_add_value(seen, key, node_id_string);

        if (udp_send(sock, "", 0, addr) < 0) {
            fprintf(stderr, "ERROR: cannot contact %s\n", key);
            continue;
        }

        print_server(NULL, node, ":\n");

        errno = 0;
        while (1) {
            char buf[MAX_MSG_SIZE];
            struct sockaddr_in from;
            ssize_t r = udp_read(sock, buf, sizeof(buf), &from);
            if (r < 0) {
                if (errno == EAGAIN) break;
                fprintf(stderr, "ERROR: read from %s failed\n", key);
                break;
            }
            if (from.sin_addr.s_addr != addr->sin_addr.s_addr ||
                ntohs(from.sin_port) != ntohs(addr->sin_port)) {
                printf("/!\\ FROM %s:%d: ",
                       inet_ntoa(from.sin_addr), ntohs(from.sin_port));
                }
            fwrite(buf, 1, (size_t)r, stdout);
        }
        printf("\n");
    }

    Htable_free(&seen);
    close(sock);
    ring_free(&ring);
    return 0;

}
