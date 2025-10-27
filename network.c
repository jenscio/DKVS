/**
 * @file network.c
 * @brief Implementation of network.h
 *
 */

#include "network.h"
#include "error.h"

#ifdef DEBUG
#include <arpa/inet.h>
#endif

#include <assert.h>
#include <stdbool.h>
#include <netinet/in.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "args.h"
#include "socket_layer.h"
#include "config.h"
#include "client.h"
#include "node.h"
#include "node_list.h"
#include <unistd.h>
#include <errno.h>


// ======================================================================

static bool addr_in_list(const node_list_t *l, const struct sockaddr_in *from) {
    for (size_t i = 0; i < l->size; i++) {
        if (l->nodes[i].addr_s.sin_addr.s_addr == from->sin_addr.s_addr &&
            l->nodes[i].addr_s.sin_port        == from->sin_port) {
            return true;
            }
    }
    return false;
}
// ======================================================================
static int server_get_send(int fd, struct sockaddr_in server_addr, dkvs_const_key_t key)
{
    M_REQUIRE_NON_NULL(key);
    size_t key_len = strlen(key);
    debug_printf("server_get_send(): asking for key \"%s\" to %s:%d\n",
                 key, inet_ntoa(server_addr.sin_addr), ntohs(server_addr.sin_port));

    ssize_t sent = udp_send(fd, key, key_len, &server_addr);
    if (sent < 0 || (size_t)sent != key_len) {
        return ERR_NETWORK;
    }
    return ERR_NONE;
}

// ======================================================================
static int server_get_recv(int fd, dkvs_value_t* value)
{
    M_REQUIRE_NON_NULL(value);

    char buf[MAX_MSG_ELEM_SIZE + 1];
    struct sockaddr_in from;
    ssize_t r = udp_read(fd, buf, MAX_MSG_ELEM_SIZE, &from);
    if (r < 0) {
        return ERR_NETWORK;
    }
    if (r == 1 && buf[0] == '\0') {
        return ERR_NOT_FOUND;
    }
    if ((size_t)r > MAX_MSG_ELEM_SIZE) {
        return ERR_NETWORK;
    }
    buf[r] = '\0';
    *value = strdup(buf);
    if (*value == NULL) {
        return ERR_OUT_OF_MEMORY;
    }
    return ERR_NONE;
}


// ============================================================================
/**
 * @brief small private helper function for network_get() to keep track of the answers received.
 * @param table the hash table used to keep track of the count of the answers
 * @param answer the answer received
 * @return the number of times the answer has been received so far
 */
int increment_quorum(Htable_t* table_answers, dkvs_value_t answer) {
    M_REQUIRE_NON_NULL(table_answers);
    M_REQUIRE_NON_NULL(answer);
    dkvs_value_t count_string = Htable_get_value(table_answers,answer);
    if (count_string == NULL) {
        char one_string[2] = "\x01";
        if (Htable_add_value(table_answers,answer,one_string) != ERR_NONE) {
            return ERR_INVALID_ARGUMENT;
        }
        return 1;
    }
    ++count_string[0];
    if (Htable_add_value(table_answers,answer,count_string) != ERR_NONE) {
        return ERR_INVALID_ARGUMENT;
    }
    int ret = (unsigned char) count_string[0];
    free(count_string);
    return ret;
}

// ======================================================================
int network_get(const client_t* client, dkvs_const_key_t key, dkvs_key_t* value)
{
    M_REQUIRE_NON_NULL(client);
    M_REQUIRE_NON_NULL(key);
    M_REQUIRE_NON_NULL(value);

    if (strlen(key) > MAX_MSG_ELEM_SIZE) {
        return ERR_INVALID_ARGUMENT;
    }

    node_list_t candidates;
    int err = ring_get_nodes_for_key(&client->ring, &candidates, client->args.total_servers, key);
    if (err != ERR_NONE) {
        return err;
    }

    int sock = get_socket(CLI_TIMEOUT);
    if (sock < 0) {
        node_list_free(&candidates);
        return ERR_NETWORK;
    }

    for (size_t i = 0; i < candidates.size; i++) {
        (void) server_get_send(sock, candidates.nodes[i].addr_s, key);
    }
    size_t needed = client->args.get_needed;
    Htable_t* htable_answers = Htable_construct(candidates.size);
    size_t i = 0;
    size_t not_found_received = 0;
    bool quorum_reached = false;

    while (i < candidates.size && !quorum_reached) {
        dkvs_value_t answer;
        int ret = server_get_recv(sock, &answer);
        if (ret == ERR_NOT_FOUND) {
            not_found_received++;
        } else if (ret == ERR_NONE) {
            int count = increment_quorum(htable_answers,answer);
            if (count <= 0) {
                free(answer);
                Htable_free(&htable_answers);
                return ERR_INVALID_ARGUMENT;
            }
            if (count >= (int) needed) {
                quorum_reached = true;
                *value = answer;
            } else {
                free(answer);
            }
        }
        i++;
    }

    node_list_free(&candidates);
    Htable_free(&htable_answers);
    if (!quorum_reached) {
        if (not_found_received >= client->args.get_needed) {
            return ERR_NOT_FOUND;
        }

        return ERR_NETWORK;
    }
    return ERR_NONE;
}

// ======================================================================
static int server_put_send(int fd, struct sockaddr_in server_addr,
                           dkvs_const_key_t key, dkvs_const_value_t value)
{
    M_REQUIRE_NON_NULL(key);
    M_REQUIRE_NON_NULL(value);

    size_t key_len   = strlen(key);
    size_t value_len = strlen(value);
    size_t msg_len = key_len + 1 + value_len;
    if (msg_len > MAX_MSG_SIZE) {
        return ERR_INVALID_ARGUMENT;
    }

    char buf[MAX_MSG_SIZE];
    memcpy(buf, key, key_len);
    buf[key_len] = '\0';
    memcpy(buf + key_len + 1, value, value_len);

    ssize_t sent = udp_send(fd, buf, msg_len, &server_addr);
    if (sent < 0 || (size_t)sent != msg_len) {
        return ERR_NETWORK;
    }
    return ERR_NONE;
}

// ======================================================================
int network_put(const client_t* client, dkvs_const_key_t key, dkvs_const_value_t value)
{
    M_REQUIRE_NON_NULL(client);
    M_REQUIRE_NON_NULL(key);
    M_REQUIRE_NON_NULL(value);
    if (strlen(key)   > MAX_MSG_ELEM_SIZE) return ERR_INVALID_ARGUMENT;
    if (strlen(value) > MAX_MSG_ELEM_SIZE) return ERR_INVALID_ARGUMENT;

    node_list_t candidates;
    int err = ring_get_nodes_for_key(&client->ring, &candidates, client->args.total_servers,key);
    if (err != ERR_NONE) {
        return err;
    }
    int sock = get_socket(CLI_TIMEOUT);
    if (sock < 0) {
        node_list_free(&candidates);
        return ERR_NETWORK;
    }

    for (size_t i = 0; i < candidates.size; i++) {
        (void) server_put_send(sock, candidates.nodes[i].addr_s, key, value);
    }


    size_t needed = client->args.put_needed;
    size_t success_count = 0;
    int last_err = ERR_NETWORK;
    char recv_buf[MAX_MSG_SIZE];
    struct sockaddr_in from;

    while (success_count < needed) {
        ssize_t r = udp_read(sock, recv_buf, sizeof(recv_buf), &from);
        if (r < 0) {
            if (errno == EAGAIN)
                break;
            else
                continue;
        }

        if (!addr_in_list(&candidates, &from)) {
            continue;
        }

        if (r > 0) success_count++;
    }

    node_list_free(&candidates);
    if (success_count >= needed) {
        return ERR_NONE;
    } else {
        return last_err;
    }
}
