#include "hashtable.h"
#include "error.h"
#include "util.h"
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <stdio.h>  // for snprintf

/**
 * @brief Represents a bucket (node) in a chained hash table
 */
typedef struct bucket {
    kv_pair_t       kv;
    struct bucket*  next;
} bucket_t;

Htable_t* Htable_construct(size_t size) {
    Htable_t* htable = malloc(sizeof(Htable_t));
    if (!htable) return NULL;
    htable->table = calloc(size, sizeof(bucket_t*));
    if (!htable->table) { free(htable); return NULL; }
    htable->size = size;
    return htable;
}

void kv_pair_free(kv_pair_t *kv) {
    if (!kv) return;
    free(kv->key);
    free(kv->value);
}

void Htable_free_content(Htable_t* table) {
    if (!table) return;
    for (size_t i = 0; i < table->size; ++i) {
        bucket_t* cur = table->table[i];
        while (cur) {
            bucket_t* tmp = cur;
            cur = cur->next;
            kv_pair_free(&tmp->kv);
            free(tmp);
        }
        table->table[i] = NULL;
    }
}

void Htable_free(Htable_t** p_table) {
    if (!p_table || !*p_table) return;
    Htable_free_content(*p_table);
    free((*p_table)->table);
    free(*p_table);
    *p_table = NULL;
}

int Htable_add_value(Htable_t* table, dkvs_const_key_t key, dkvs_const_value_t value) {
    M_REQUIRE_NON_NULL(table);
    M_REQUIRE_NON_NULL(key);
    M_REQUIRE_NON_NULL(value);

    size_t idx = hash_function(key, table->size);
    if (idx == SIZE_MAX) return ERR_INVALID_ARGUMENT;

    // replace if present
    for (bucket_t* cur = table->table[idx]; cur; cur = cur->next) {
        if (strcmp(cur->kv.key, key) == 0) {
            char *nv = strdup(value);
            M_REQUIRE_NON_NULL(nv);
            free(cur->kv.value);
            cur->kv.value = nv;
            return ERR_NONE;
        }
    }

    // otherwise prepend new bucket
    bucket_t* nb = malloc(sizeof(bucket_t));
    M_REQUIRE_NON_NULL(nb);
    nb->kv.key   = strdup(key);
    nb->kv.value = strdup(value);
    if (!nb->kv.key || !nb->kv.value) {
        free(nb->kv.key);
        free(nb->kv.value);
        free(nb);
        return ERR_INVALID_ARGUMENT;
    }
    nb->next = table->table[idx];
    table->table[idx] = nb;
    return ERR_NONE;
}

dkvs_value_t Htable_get_value(const Htable_t* table, dkvs_const_key_t key) {
    if (!table || !key) return NULL;
    size_t idx = hash_function(key, table->size);
    if (idx == SIZE_MAX) return NULL;
    for (bucket_t* cur = table->table[idx]; cur; cur = cur->next) {
        if (strcmp(cur->kv.key, key) == 0)
            return strdup(cur->kv.value); //return strdup(cur->kv.value);
    }
    return NULL;
}

size_t hash_function(dkvs_const_key_t key, size_t size) {
    if (!key || size == 0) return SIZE_MAX;
    size_t h = 0;
    for (const unsigned char *p = (const unsigned char*)key; *p; ++p) {
        h += *p;
        h += (h << 10);
        h ^= (h >> 6);
    }
    h += (h << 3);
    h ^= (h >> 11);
    h += (h << 15);
    return h % size;
}

void Htable_print(const Htable_t* table) {
    if (!table) return;
    if (table->size == 0) {
        puts("<Empty HashTable>");
        return;
    }
    for (size_t i = 0; i < table->size; ++i) {
        for (bucket_t* b = table->table[i]; b; b = b->next) {
            printf("%s: %s\n", b->kv.key, b->kv.value);
        }
    }
}

/**
 * @brief prints the content of a hashtable in a buffer, starting from index `from`
 *
 * Now with correct newlines so the e2e parser sees lines!
 */
int Htable_dump(const Htable_t* table,
                size_t from,
                size_t* to,
                char* buffer,
                size_t buffer_size)
{
    if (!table || !buffer || buffer_size == 0 || !to)
        return ERR_INVALID_ARGUMENT;
    if (from >= table->size)
        return ERR_INVALID_CONFIG;

    size_t used = 0;

    // 1) If this is the first chunk, emit the "storing N key-value pairs:\n" header
    if (from == 0) {
        size_t total_kv = 0;
        for (size_t i = 0; i < table->size; ++i) {
            for (bucket_t* b = table->table[i]; b; b = b->next)
                total_kv++;
        }
        int hlen = snprintf(buffer, buffer_size,
                            "storing %zu key-value pairs:\n",
                            total_kv);
        if (hlen < 0 || (size_t)hlen >= buffer_size) {
            *to = from;
            return ERR_INVALID_CONFIG;
        }
        used = (size_t)hlen;
    }

    bool printed_any = false;
    size_t idx = from;

    // 2) Dump as many buckets as will fit
    for (; idx < table->size; ++idx) {
        bucket_t* head = table->table[idx];
        if (!head) continue;

        // compute how many bytes this bucket would require (including "\n")
        size_t needed = 0;
        for (bucket_t* b = head; b; b = b->next) {
            needed += strlen(b->kv.key)
                    + 5     /* " --> " */
                    + strlen(b->kv.value)
                    + 1;    /* "\n" */
        }
        if (used + needed > buffer_size) break;

        // actually print them, one per line
        for (bucket_t* b = head; b; b = b->next) {
            int len = snprintf(buffer + used,
                               buffer_size - used,
                               "%s --> %s\n",
                               b->kv.key,
                               b->kv.value);
            if (len < 0 || (size_t)len > buffer_size - used) {
                *to = from;
                return ERR_RUNTIME;
            }
            used += (size_t)len;
        }
        printed_any = true;
    }

    *to = idx;
    if (!printed_any) {
        *to = from;
        return ERR_INVALID_CONFIG;
    }
    return ERR_NONE;
}
