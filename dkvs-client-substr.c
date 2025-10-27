#include "network.h"
#include "error.h"
#include "util.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>

int cli_client_substr(client_t *client, int argc, char **argv) {

    M_REQUIRE_NON_NULL(argv);
    M_REQUIRE_NON_NULL(client);

    if (argc != 4) {
        printf("FAIL\n");
        fprintf(stderr, "ERROR: Invalid command\n");
        return ERR_INVALID_COMMAND;
    }

    const char *key_src = argv[0];
    const char *pos_str = argv[1];
    const char *len_str = argv[2];
    const char *key_dst = argv[3];

    dkvs_value_t val = NULL;
    int ret = network_get(client, key_src, &val);
    if (ret != ERR_NONE) {
        printf("FAIL\n");
        if (ret == ERR_NOT_FOUND) {
            fprintf(stderr, "ERROR: Not found\n");
        }
        return ret;
    }
    size_t val_len = strlen(val);

    errno = 0;
    int64_t pos_signed;
    if (pos_str[0] == '-') {
        if (pos_str[1] == '\0') {
            printf("FAIL\n");
            fprintf(stderr, "ERROR: Invalid command\n");
            free(val);
            return ERR_INVALID_COMMAND;
        }
        uint64_t abs_pos = atouint64(pos_str + 1);
        if (errno == ERANGE) {
            printf("FAIL\n");
            fprintf(stderr, "ERROR: Invalid command\n");
            free(val);
            return ERR_INVALID_COMMAND;
        }
        pos_signed = -(int64_t)abs_pos;
    } else {
        uint64_t tmp = atouint64(pos_str);
        if (errno == ERANGE) {
            printf("FAIL\n");
            fprintf(stderr, "ERROR: Invalid command\n");
            free(val);
            return ERR_INVALID_COMMAND;
        }
        pos_signed = (int64_t)tmp;
    }

    errno = 0;
    if (len_str[0] == '-') {
        printf("FAIL\n");
        fprintf(stderr, "ERROR: Invalid command\n");
        free(val);
        return ERR_INVALID_COMMAND;
    }
    uint64_t len = atouint64(len_str);
    if (errno == ERANGE) {
        printf("FAIL\n");
        fprintf(stderr, "ERROR: Invalid command\n");
        free(val);
        return ERR_INVALID_COMMAND;
    }

    //we compute the "true" starting position. If pos_signed < 0 then we start at the end, else at the beginning
    int64_t temp_start = (pos_signed >= 0)
                          ? pos_signed
                          : (int64_t)val_len + pos_signed;

    if (temp_start < 0 || temp_start >= (int64_t)val_len) {
        printf("FAIL\n");
        fprintf(stderr, "ERROR: Invalid command\n");
        free(val);
        return ERR_INVALID_COMMAND;
    }
    size_t start = (size_t)temp_start;

    if (len > val_len - start) {
        printf("FAIL\n");
        fprintf(stderr, "ERROR: Invalid command\n");
        free(val);
        return ERR_INVALID_COMMAND;
    }

    char *substring = strndup(val + start, (size_t)len);
    if (substring == NULL) {
        printf("FAIL\n");
        free(val);
        return ERR_OUT_OF_MEMORY;
    }

    ret = network_put(client, key_dst, substring);
    free(substring);
    if (ret != ERR_NONE) {
        printf("FAIL\n");
        free(val);
        return ret;
    }

    printf("OK\n");
    free(val);
    return ERR_NONE;
}
