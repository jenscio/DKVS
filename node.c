#include "node.h"
#include <stdlib.h>
#include <string.h>
#include "util.h"
#include "socket_layer.h"

int node_init(node_t *node, const char *ip, uint16_t port, size_t node_id) {
    M_REQUIRE_NON_NULL(node);
    M_REQUIRE_NON_NULL(ip);

    if (strlen(ip) >= MAX_ADDR_LENGTH)
        return ERR_INVALID_ARGUMENT;
    strcpy(node->addr, ip);
    node->port = port;
    node->node_id = node_id;

    // build input string for SHA
    char buf[64];
    int len = snprintf(buf, sizeof(buf), "%s %u %zu", ip, port, node_id);
    if (len < 0 || (size_t)len >= sizeof(buf)) {
        return ERR_INVALID_CONFIG;
    }

    // compute SHA-1
    if (!SHA1((const unsigned char*) buf, (size_t)len, node->sha)) {
        return ERR_INVALID_CONFIG;
    }

    // init real adress 
    int err = get_server_addr(ip, port, &node->addr_s);
    if (err != ERR_NONE) {
        return err;
    }

    return ERR_NONE;
}

int node_cmp_sha(const node_t *first, const node_t *second) {
    if (!first || !second) return 0;
    return memcmp(first->sha, second->sha, SHA_DIGEST_LENGTH);
}

int node_cmp_server_addr(const node_t *first, const node_t *second) {
    if (!first || !second) return 0;
    return memcmp(&first->addr_s, &second->addr_s, sizeof(struct sockaddr_in));
}

void node_end(node_t *node _unused) {
    // Nothing to do for now
}
