#include "network.h"
#include "error.h"
#include <stdio.h>
#include "config.h"
#include <stdlib.h>

int cli_client_get(client_t *client, int argc, char **argv)
{
    M_REQUIRE_NON_NULL(client);
    M_REQUIRE_NON_NULL(argv);

    if (argc != 1) return ERR_INVALID_COMMAND;

    if (argv[0][0] == '\0') {
        // no key → invalid argument
        return ERR_INVALID_ARGUMENT;
    }

    dkvs_const_key_t key = argv[0];
    dkvs_value_t value = NULL;

    if (strlen(key) > MAX_MSG_ELEM_SIZE) {
        return ERR_INVALID_ARGUMENT;
    }

    int err = network_get(client, key, &value);

    if (err == ERR_NONE) {
        printf("OK %s\n", value);
        free(value);
    } else {
        printf("FAIL\n");
    }

    return err;
}

