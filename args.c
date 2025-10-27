#include "args.h"
#include <errno.h>
#include "error.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include "util.h"
#include <limits.h>


/**
 * @brief A small helper function for converting a string into a signed (64bit) int
 *        Using strtol()
 * @param string the string containing a number (which may be negative)
 * @param result (output) the resulting number (int64_t)
 * @return ERR_INVALID_ARGUMENT if arguments invalid or out of range; ERR_NONE otherwise
 */
int string2int(char* string, int64_t* result) {
    M_REQUIRE_NON_NULL(string);
    char *endptr;
    long int retval = strtol(string, &endptr, 10); // long int as strtol returns a long int
    if (endptr == string ) return ERR_INVALID_ARGUMENT; // no digits found
    if (*endptr != '\0') return ERR_INVALID_ARGUMENT; // invalid character found
    *result = retval;
    return ERR_NONE;
}

int parse_opt_args(args_t *args, size_t supported_args, int *argc, char ***rem_argv) {
    M_REQUIRE_NON_NULL(args);
    M_REQUIRE_NON_NULL(argc);
    M_REQUIRE_NON_NULL(rem_argv);
    M_REQUIRE_NON_NULL(*rem_argv);

    int n_provided = 0, r_provided = 0, w_provided = 0;
    int64_t n_val = 0, r_val = 0, w_val = 0;

    int i = 0;
    while (i < *argc) {
        char *arg = (*rem_argv)[i];
        if (strcmp(arg, "--") == 0) {
            i++;
            break;
        }
        if (strcmp(arg, "-n") == 0 || strcmp(arg, "-r") == 0 || strcmp(arg, "-w") == 0) {
            if (i + 1 >= *argc) return ERR_INVALID_COMMAND;
            char *val = (*rem_argv)[i+1];
            int64_t tmp;
            if (string2int(val, &tmp) != ERR_NONE || tmp <= 0) {
                return ERR_INVALID_COMMAND;
            }
            if (strcmp(arg, "-n") == 0 && (supported_args & TOTAL_SERVERS)) {
                n_provided = 1;  n_val = tmp;
            }
            if (strcmp(arg, "-r") == 0 && (supported_args & GET_NEEDED)) {
                r_provided = 1;  r_val = tmp;
            }
            if (strcmp(arg, "-w") == 0 && (supported_args & PUT_NEEDED)) {
                w_provided = 1;  w_val = tmp;
            }
            i += 2;
        }
        else {
            return ERR_INVALID_COMMAND;
        }
    }

    *rem_argv = &(*rem_argv)[i];
    *argc = *argc - i;

    if (!n_provided) {
        if (r_provided || w_provided) {
            n_val = (r_val > w_val) ? r_val : w_val;
        } else {
            n_val = DKVS_DEFAULT_N;
        }
    }

    if (!r_provided) {
        r_val = (n_val < DKVS_DEFAULT_R) ? n_val : DKVS_DEFAULT_R;
    }
    if (!w_provided) {
        w_val = (n_val < DKVS_DEFAULT_W) ? n_val : DKVS_DEFAULT_W;
    }

    if (r_val > n_val || w_val > n_val) {
        return ERR_INVALID_COMMAND;
    }

    if (r_val > UCHAR_MAX) {
        return ERR_INVALID_COMMAND;
    }

    args->total_servers = (size_t) n_val;
    args->get_needed   = (size_t) r_val;
    args->put_needed   = (size_t) w_val;

    return ERR_NONE;
}
