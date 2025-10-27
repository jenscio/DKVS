#include "network.h"
#include "error.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int cli_client_find(client_t *client, int argc, char **argv) {

    M_REQUIRE_NON_NULL(client);
    M_REQUIRE_NON_NULL(argv);

    if (argc != 2) {
        fprintf(stderr, "ERROR: Invalid command\n");
        return ERR_INVALID_COMMAND;
    }

    const char *key1 = argv[0];
    const char *key2 = argv[1];
    
    dkvs_value_t val1 = NULL, val2 = NULL;
    int ret;

    ret = network_get(client, key1, &val1);
    if (ret != ERR_NONE) {
        printf("FAIL\n");
        if (ret == ERR_NOT_FOUND)
            fprintf(stderr, "ERROR: Not found\n");
        return ret;
    }

    ret = network_get(client, key2, &val2);
    if (ret != ERR_NONE) {
        printf("FAIL\n");
        if (ret == ERR_NOT_FOUND)
            fprintf(stderr, "ERROR: Not found\n");
        free(val1);
        return ret;
    }

    int pos = -1;
    if (val2[0] == '\0') {
        pos = 0;
    } else {
        char *p = strstr(val1, val2);
        if (p != NULL) {
            pos = (int)(p - val1);
        }
    }

    printf("OK %d\n", pos);
    free(val1);
    free(val2);
    return ERR_NONE;
}
