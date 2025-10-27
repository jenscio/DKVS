#include "network.h"
#include "error.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int cli_client_cat(client_t *client, int argc, char **argv) {

    M_REQUIRE_NON_NULL(client);
    M_REQUIRE_NON_NULL(argv);

    if (argc < 2) {
        fprintf(stderr, "ERROR: Invalid command\n");
        return ERR_INVALID_COMMAND;
    }
    
    const char *key_dst = argv[argc - 1];

    int key_nb = argc - 1; 

    char *concatenated = NULL;
    size_t total_len = 0;
    int success = 1;

    for (int i = 0; i < key_nb; i++) {
        const char *key = argv[i];
        dkvs_value_t val = NULL;

        int ret = network_get(client, key, &val);
        if (ret != ERR_NONE || val == NULL) {
            printf("FAIL\n");
            if (ret == ERR_NOT_FOUND) {
                fprintf(stderr, "ERROR: Not found\n");
            }
            success = 0;
            break;
        }

        size_t val_len = strlen(val);
        char *new_concatenated = realloc(concatenated, total_len + val_len + 1);
        if (new_concatenated == NULL) {
            printf("FAIL\n");
            free(concatenated);
            free(val);
            return ERR_OUT_OF_MEMORY;
        }
        concatenated = new_concatenated;
        memcpy(concatenated + total_len, val, val_len);
        total_len += val_len;
        concatenated[total_len] = '\0'; 

        free(val);
    }

    if (!success) {
        free(concatenated);
        return ERR_NOT_FOUND;
    }
  
    int ret = network_put(client, key_dst, concatenated);
    free(concatenated); 
    if (ret != ERR_NONE) {
        printf("FAIL\n");
        return ret;
    }

    printf("OK\n");
    return ERR_NONE;
}
