#include "dkvs-client-cmds.h"
#include "network.h"
#include "error.h"
#include "config.h"
#include <stdio.h>

int cli_client_put(client_t *client, int argc, char **argv) {
    M_REQUIRE_NON_NULL(client);
    M_REQUIRE_NON_NULL(argv);

    if (argc != 2) return ERR_INVALID_COMMAND;

    dkvs_const_key_t key = argv[0];
    dkvs_const_value_t value = argv[1];

    if (strlen(key) > MAX_MSG_ELEM_SIZE || strlen(value) > MAX_MSG_ELEM_SIZE) {
        return ERR_INVALID_ARGUMENT;
    }
    
    //int err = network_put(client, key, value);
    //if (err == ERR_NONE) {
    //    printf("OK\n");
    //} else {
    //    printf("FAIL\n");
    //}
    //return err;
    int err = network_put(client, key, value);
    if (err == ERR_NONE) {
        printf("OK\n");
        return ERR_NONE;
    } else {
        printf("FAIL\n");
        fprintf(stderr, "ERROR: %s\n", ERR_MSG(err));
        return err;
    }
}


