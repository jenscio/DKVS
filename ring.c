#include "ring.h"

#include <stdbool.h>
#include <string.h>
#include <netinet/in.h> 

int ring_init(ring_t *ring) {

    M_REQUIRE_NON_NULL(ring);

    int err = get_nodes(ring);
    if (err) {
        return err;
    }
    //  order by SHA-1
    node_list_sort(ring,node_cmp_sha);
    return ERR_NONE;
}

void ring_free(ring_t *ring) {
    if (!ring)
        return;
    node_list_free(ring);
}

int ring_get_nodes_for_key(
    const ring_t *ring,
    node_list_t *list,
    size_t wanted_list_size,
    dkvs_const_key_t key
) {

    M_REQUIRE_NON_NULL(ring);
    M_REQUIRE_NON_NULL(key);
    M_REQUIRE_NON_NULL(list);
    if (wanted_list_size == 0)
        return ERR_INVALID_ARGUMENT;

    if (wanted_list_size > ring->size)
        wanted_list_size = ring->size;

    unsigned char key_sha[SHA_DIGEST_LENGTH];
    if (!SHA1((const unsigned char*)key, strlen(key), key_sha))
        return ERR_INVALID_CONFIG;

    list->nodes = NULL;
    list->size  = 0;

    size_t idx = 0;
    while (idx < ring->size &&
           memcmp(ring->nodes[idx].sha, key_sha, SHA_DIGEST_LENGTH) < 0)
        idx++;
    if (idx == ring->size)
        idx = 0;

    size_t scanned = 0;
    while (list->size < wanted_list_size && scanned < ring->size) {
        size_t i = (idx + scanned) % ring->size;
        const node_t *candidate = &ring->nodes[i];
        scanned++;

        bool duplicate = false;
        for (size_t j = 0; j < list->size; ++j) {
            if (memcmp(&list->nodes[j].addr_s,
                       &candidate->addr_s,
                       sizeof(struct sockaddr_in)) == 0) {
                duplicate = true;
                break;
            }
        }
        if (duplicate)
            continue;
        int err = node_list_add(list, *candidate);
        if (err) {
            node_list_free(list);
            return err;
        }
    }

    return ERR_NONE;
}



