#include "security.h"

#include <math.h>
#include <openssl/crypto.h>
#include <openssl/evp.h>
#include <openssl/hmac.h>
#include <openssl/rand.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

void sec_state_init(sec_state_t *state) {
    if (!state) return;
    memset(state, 0, sizeof(*state));
}

uint64_t sec_monotonic_ms(void) {
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) return 0;
    return (uint64_t)ts.tv_sec * 1000ULL + (uint64_t)ts.tv_nsec / 1000000ULL;
}

static int hex_nibble(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return 10 + (c - 'a');
    if (c >= 'A' && c <= 'F') return 10 + (c - 'A');
    return -1;
}

int sec_load_key_hex(const char *env_name, uint8_t *out_key, size_t key_len) {
    const char *hex = getenv(env_name ? env_name : "CLOCK_HMAC_KEY");
    if (!hex || !out_key) return -1;
    if (strlen(hex) != key_len * 2) return -1;

    for (size_t i = 0; i < key_len; i++) {
        int hi = hex_nibble(hex[i * 2]);
        int lo = hex_nibble(hex[i * 2 + 1]);
        if (hi < 0 || lo < 0) {
            memset(out_key, 0, key_len);
            return -1;
        }
        out_key[i] = (uint8_t)((hi << 4) | lo);
    }
    return 0;
}

int sec_generate_nonce(uint64_t *out_nonce) {
    if (!out_nonce) return -1;
    return RAND_bytes((unsigned char *)out_nonce, sizeof(*out_nonce)) == 1 ? 0 : -1;
}

void sec_compute_hmac_sha256(const uint8_t *key, size_t key_len,
                             const uint8_t *data, size_t data_len,
                             uint8_t out_hmac[SEC_HMAC_LEN]) {
    unsigned int out_len = 0;
    HMAC(EVP_sha256(), key, (int)key_len, data, data_len, out_hmac, &out_len);
}

int sec_verify_hmac_sha256(sec_state_t *state,
                           const uint8_t *key, size_t key_len,
                           const uint8_t *data, size_t data_len,
                           const uint8_t tag[SEC_HMAC_LEN]) {
    uint8_t expected[SEC_HMAC_LEN];
    sec_compute_hmac_sha256(key, key_len, data, data_len, expected);

    int ok = (CRYPTO_memcmp(expected, tag, SEC_HMAC_LEN) == 0) ? 1 : 0;
    OPENSSL_cleanse(expected, sizeof(expected));

    if (!ok && state) state->hmac_rejects++;
    return ok;
}

int sec_validate_nonce(sec_state_t *state, uint64_t nonce,
                       uint64_t now_ms, uint64_t ttl_ms) {
    if (!state) return 0;

    size_t free_idx = SEC_NONCE_CACHE;
    size_t oldest_idx = 0;
    uint64_t oldest_exp = UINT64_MAX;

    for (size_t i = 0; i < SEC_NONCE_CACHE; i++) {
        sec_nonce_entry_t *e = &state->nonces[i];
        if (e->in_use && e->expires_at_ms <= now_ms) {
            e->in_use = 0;
        }
        if (e->in_use && e->nonce == nonce) {
            state->replay_rejects++;
            return 0;
        }
        if (!e->in_use && free_idx == SEC_NONCE_CACHE) {
            free_idx = i;
        }
        if (e->expires_at_ms < oldest_exp) {
            oldest_exp = e->expires_at_ms;
            oldest_idx = i;
        }
    }

    size_t target = (free_idx != SEC_NONCE_CACHE) ? free_idx : oldest_idx;
    state->nonces[target].nonce = nonce;
    state->nonces[target].expires_at_ms = now_ms + ttl_ms;
    state->nonces[target].in_use = 1;
    return 1;
}

int sec_check_rate_limit(sec_state_t *state, const char *client_id,
                         uint64_t now_ms, int max_per_sec) {
    if (!state || !client_id || max_per_sec <= 0) return 0;

    size_t slot = SEC_RATE_BUCKETS;
    for (size_t i = 0; i < SEC_RATE_BUCKETS; i++) {
        sec_rate_bucket_t *b = &state->buckets[i];
        if (b->client_id[0] != '\0' &&
            strncmp(b->client_id, client_id, SEC_CLIENT_ID_MAX - 1) == 0) {
            slot = i;
            break;
        }
        if (b->client_id[0] == '\0' && slot == SEC_RATE_BUCKETS) {
            slot = i;
        }
    }
    if (slot == SEC_RATE_BUCKETS) slot = 0;

    sec_rate_bucket_t *b = &state->buckets[slot];
    if (b->client_id[0] == '\0') {
        snprintf(b->client_id, sizeof(b->client_id), "%s", client_id);
        b->tokens = max_per_sec;
        b->last_refill_ms = now_ms;
    } else if (now_ms >= b->last_refill_ms && (now_ms - b->last_refill_ms) >= 1000ULL) {
        uint64_t elapsed_sec = (now_ms - b->last_refill_ms) / 1000ULL;
        long long refilled = (long long)b->tokens + (long long)elapsed_sec * max_per_sec;
        b->tokens = (refilled > max_per_sec) ? max_per_sec : (int)refilled;
        b->last_refill_ms += elapsed_sec * 1000ULL;
    }

    if (b->tokens <= 0) {
        state->rate_drops++;
        return 0;
    }
    b->tokens--;
    return 1;
}

int sec_check_offset_sanity(sec_state_t *state, double offset_sec,
                            double max_abs_sec, int operator_confirmed) {
    if (fabs(offset_sec) > max_abs_sec && !operator_confirmed) {
        if (state) state->sanity_holds++;
        return 0;
    }
    return 1;
}
