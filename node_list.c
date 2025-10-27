#include "node_list.h"
#include <ctype.h>
#include <stdlib.h>
#include <string.h>
#include "config.h"
#include <stdio.h>
#include <errno.h>
#include "util.h"
#include <arpa/inet.h>

int get_nodes(node_list_t *list) {
    M_REQUIRE_NON_NULL(list);

    // init empty list
    list->nodes = NULL;
    list->size  = 0;

    FILE *fp = fopen(DKVS_SERVERS_LIST_FILENAME, "r");
    if (!fp)
        return ERR_IO;

    char line[256];
    while (fgets(line, sizeof(line), fp)) {
        char *p = line;
        // skip whitespace and comments
        while (*p && isspace((unsigned char)*p)) p++;
        if (*p == '\0' || *p == '#')
            continue;

        char ip[16];
        char port_str[6];
        char nodes_str[21];
        if (sscanf(p, "%15s %5s %20s", ip, port_str, nodes_str) != 3) {
            fclose(fp);
            node_list_free(list);
            return ERR_INVALID_CONFIG;
        }

        // validate address format -> must return ERR_ADDRESS, pas ERR_INVALID_CONFIG
        {
            unsigned int a, b, c, d;
            char extra;
            if (sscanf(ip, "%3u.%3u.%3u.%3u%c",
                       &a, &b, &c, &d, &extra) != 4
                || a > 255 || b > 255
                || c > 255 || d > 255) {
                fclose(fp);
                node_list_free(list);
                return ERR_ADDRESS;
            }
        }

        // reject negative values in input strings
        if (port_str[0] == '-' || nodes_str[0] == '-') {
            fclose(fp);
            node_list_free(list);
            return ERR_INVALID_CONFIG;
        }

        // parse port number
        errno = 0;
        uint16_t port = atouint16(port_str);
        if (errno == ERANGE || port == 0) {
            fclose(fp);
            node_list_free(list);
            return ERR_INVALID_CONFIG;
        }

        // parse virtual nodes
        errno = 0;
        uint64_t num_nodes = atouint64(nodes_str);
        if (errno == ERANGE || num_nodes == 0) {
            fclose(fp);
            node_list_free(list);
            return ERR_INVALID_CONFIG;
        }

        for (size_t i = 1; i <= num_nodes; ++i) {
            node_t node;
            int err = node_init(&node, ip, port, i);
            if (err) {
                fclose(fp);
                node_list_free(list);
                return err;
            }
            err = node_list_add(list, node);
            if (err) {
                node_end(&node);
                fclose(fp);
                node_list_free(list);
                return err;
            }
        }
    }

    if (ferror(fp)) {
        fclose(fp);
        node_list_free(list);
        return ERR_IO;
    }

    fclose(fp);
    return ERR_NONE;
}

int node_list_add(node_list_t *list, node_t node) {
    M_REQUIRE_NON_NULL(list);

    size_t new_size = list->size + 1;
    if (new_size > list->capacity) {
        // we need to increase the capacity.
        // If the capacity was 0, set it to 100 (initial capacity), otherwise add 100
        size_t new_capacity = list->capacity == 0 ? 100 : list->capacity + 100;
        node_t *tmp = realloc(list->nodes, new_capacity * sizeof(node_t));
        if (tmp == NULL)
            return ERR_OUT_OF_MEMORY;
        list->nodes = tmp;
        list->capacity = new_capacity;
    }
    M_REQUIRE_NON_NULL(list->nodes);
    list->nodes[list->size] = node;
    list->size = new_size;
    return ERR_NONE;
}

void node_list_free(node_list_t *list) {
    if (!list)
        return;

    free(list->nodes);
    list->nodes = NULL;
    list->size = 0;
    list->capacity = 0;
}

void node_list_sort(node_list_t *list,
                    int (*comparator)(const node_t *, const node_t *)) {
    if (!list || !comparator) return;
    qsort(list->nodes, list->size, sizeof(node_t), (int(*)(const void*, const void*)) comparator);
}

void node_list_print(const node_list_t *list)
{
    if (list == NULL) return;

    for (size_t i = 0; i < list->size; ++i) {
        const node_t * const node = list->nodes + i;

        for (size_t j = 0; j < SHA_DIGEST_LENGTH; ++j) {
            printf("%02x", node->sha[j]);
        }

        printf(" (%s %d)\n", inet_ntoa(node->addr_s.sin_addr), ntohs(node->addr_s.sin_port));
    }
}
