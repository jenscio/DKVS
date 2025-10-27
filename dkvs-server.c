/**
 * @file dkvs-server.c
 * @brief server waiting for requests from the DKVS clients
 *
 */

#define _POSIX_C_SOURCE 200809L

#include "error.h"
#include "config.h"      // MAX_MSG_SIZE
#include "hashtable.h"
#include "socket_layer.h"
#include "util.h"
#include <netinet/in.h>
#include <arpa/inet.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <stdio.h>
#include <stdbool.h>
#include <pthread.h>
#include <signal.h>

#define HTABLE_SIZE 256
static Htable_t *g_table = NULL;
static pthread_mutex_t g_table_mutex;

// define thread argument struct
typedef struct {
    int                 fd; // the socket of the server
    struct sockaddr_in  client_addr; // address of the client
    char                buf[MAX_MSG_SIZE]; // the buffer where we received the message
    ssize_t             buf_len;
} client_data_t;

// ======================================================================
static int server_get(int fd, dkvs_const_key_t key,
                      const struct sockaddr_in *client,
                      const Htable_t* table)
{
    M_REQUIRE_NON_NULL(key);
    M_REQUIRE_NON_NULL(client);
    M_REQUIRE_NON_NULL(table);

    pthread_mutex_lock(&g_table_mutex);
    dkvs_value_t stored = Htable_get_value(table, key);
    //usleep(100000);
    pthread_mutex_unlock(&g_table_mutex);
    ssize_t sent;
    if (stored != NULL) {
        size_t len = strlen(stored);
        sent = udp_send(fd, stored, len, client);
        free(stored);
        if (sent < 0 || (size_t)sent != len) {
            return ERR_NETWORK;
        }
    } else {
        char zero = '\0';
        sent = udp_send(fd, &zero, 1, client);
        if (sent < 0 || sent != 1) {
            return ERR_NETWORK;
        }
    }
    return ERR_NONE;
}

// ======================================================================
static int server_put(int fd, dkvs_const_key_t key, dkvs_const_value_t value,
                      const struct sockaddr_in *client, Htable_t* table)
{
    M_REQUIRE_NON_NULL(key);
    M_REQUIRE_NON_NULL(value);
    M_REQUIRE_NON_NULL(client);
    M_REQUIRE_NON_NULL(table);

    pthread_mutex_lock(&g_table_mutex);
    int err = Htable_add_value(table, key, value);
    pthread_mutex_unlock(&g_table_mutex);
    ssize_t sent;
    if (err != ERR_NONE) {
        sent = udp_send(fd, "", 0, client);
        return err;
    }
    char zero = '\0';
    sent = udp_send(fd, &zero, 1, client);
    if (sent < 0 || sent != 1) {
        return ERR_NETWORK;
    }
    return ERR_NONE;
}

// ======================================================================
static int out(int error_code)
{
    if (error_code != ERR_NONE) {
        fprintf(stderr, "ERROR: %s\n", ERR_MSG(error_code));
    }
    return error_code;
}



// ======================================================================
static int server_dump(int fd, const struct sockaddr_in *cli_addr, Htable_t* table) {
    M_REQUIRE_NON_NULL(cli_addr);
    M_REQUIRE_NON_NULL(table);

    size_t from = 0, to;
    char buffer[MAX_MSG_SIZE];

    while (from < table->size) {
        pthread_mutex_lock(&g_table_mutex);
        int derr = Htable_dump(table, from, &to, buffer, sizeof(buffer));
        pthread_mutex_unlock(&g_table_mutex);
        if (derr != ERR_NONE) {
            return derr;
        }
        size_t len = strlen(buffer);
        ssize_t sent = udp_send(fd, buffer, len, cli_addr);
        if (sent < 0 || (size_t)sent != len) {
            return ERR_NETWORK;
        }
        if (to <= from) break;
        from = to;
    }
    return ERR_NONE;
}
// ======================================================================
static void *handle_client(void *arg) {
    client_data_t *d = (client_data_t*)arg;

    sigset_t mask;
    sigemptyset(&mask);
    sigaddset(&mask, SIGINT);
    sigaddset(&mask, SIGTERM);
    pthread_sigmask(SIG_BLOCK, &mask, NULL);

    if (d->buf_len == 0) {
        server_dump(d->fd, &d->client_addr, g_table);
    } else {
        char *sep = memchr(d->buf, '\0', (size_t)d->buf_len);
        if (sep == NULL) {
            size_t klen = (size_t)d->buf_len;
            if (klen > MAX_MSG_SIZE) klen = MAX_MSG_SIZE;
            char key[MAX_MSG_SIZE + 1];
            memcpy(key, d->buf, klen);
            key[klen] = '\0';
            server_get(d->fd, key, &d->client_addr, g_table);
        } else {
            size_t key_len = (size_t)(sep - d->buf);
            if (key_len > MAX_MSG_SIZE) key_len = MAX_MSG_SIZE;
            char key[MAX_MSG_SIZE + 1];
            memcpy(key, d->buf, key_len);
            key[key_len] = '\0';
            size_t val_len = (size_t)d->buf_len - key_len - 1;
            if (val_len > MAX_MSG_SIZE) val_len = MAX_MSG_SIZE;
            char value[MAX_MSG_SIZE + 1];
            memcpy(value, sep + 1, val_len);
            value[val_len] = '\0';
            server_put(d->fd, key, value, &d->client_addr, g_table);
        }
    }


    free(d);
    return NULL;
}
// ======================================================================
int main(int argc, char **argv)
{
    pthread_attr_t attr;
    pthread_attr_init(&attr);
    pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_DETACHED);

    // usage: dkvs-server <IP> <port> [<key> <value> ...]
    if ((argc < 3) || (argc % 2 == 0))
        return out(ERR_INVALID_COMMAND);

    // --------------- Get port number ---------------
    errno = 0;
    uint16_t port = atouint16(argv[2]);
    if (errno == ERANGE || port == 0)
        return out(ERR_INVALID_ARGUMENT);

    // --------------- Launch UDP server ---------------
    int serv_sock = udp_server_init(argv[1], port, 0);
    if (serv_sock < 0) {
        return out(serv_sock);
    }
    debug_printf("Server listening on %s:%d\n", argv[1], port);

    // --------------- Init Hash table ---------------
    Htable_t* table = Htable_construct(HTABLE_SIZE);
    if (table == NULL) {
        close(serv_sock);
        return out(ERR_OUT_OF_MEMORY);
    }

    g_table = table;
    if (pthread_mutex_init(&g_table_mutex, NULL) != 0) {
        close(serv_sock);
        Htable_free(&table);
        return out(ERR_OUT_OF_MEMORY);

    }

    // --------------- Preload initial key-value pairs ---------------
    for (int i = 3; i + 1 < argc; i += 2) {
        int err = Htable_add_value(table, argv[i], argv[i+1]);
        if (err != ERR_NONE) {
            close(serv_sock);
            Htable_free(&table);
            return out(err);
        }
    }

    // --------------- Listening loop ---------------
    while (true) {
        client_data_t *d = malloc(sizeof(*d));
        if (!d) continue;
        d->fd = serv_sock;
        struct sockaddr_in from;
        d->buf_len = udp_read(serv_sock, d->buf, sizeof(d->buf), &from);
        if (d->buf_len < 0) {
            free(d);
            if (errno == EINTR) continue;
            break;
        }
        d->client_addr = from;

        // spawn a thread to handle client request
        pthread_t tid;
        pthread_create(&tid, &attr, handle_client, d);
    }

    close(serv_sock);
    pthread_attr_destroy(&attr);
    pthread_mutex_destroy(&g_table_mutex);
    Htable_free(&g_table);
    return out(ERR_NONE);
}
