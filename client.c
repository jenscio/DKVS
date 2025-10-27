#include "client.h"
#include "args.h"
#include "ring.h"
#include "error.h"
#include <stdlib.h>
#include <stdio.h>
#include "socket_layer.h"
#include <unistd.h>

int client_init(client_t *client, size_t supported_args, int *argc, char ***argv) {

    M_REQUIRE_NON_NULL(client);
    M_REQUIRE_NON_NULL(argc);
    M_REQUIRE_NON_NULL(argv);

    int err = parse_opt_args(&client->args, supported_args, argc, argv);
    if (err != ERR_NONE) return err;

    err = ring_init(&client->ring);
    if (err != ERR_NONE) return err;

    client->sockfd = ERR_NETWORK;

    return ERR_NONE;
}

void client_end(client_t *client) {
    if (client != NULL){
        close(client->sockfd);
        ring_free(&client->ring);
    }
}




