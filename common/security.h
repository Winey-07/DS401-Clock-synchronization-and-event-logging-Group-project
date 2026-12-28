#ifndef SECURITY_H
#define SECURITY_H

#include <stddef.h>
#include <stdint.h>

#define SEC_KEY_LEN        32
#define SEC_HMAC_LEN       32
#define SEC_NONCE_CACHE    256
#define SEC_RATE_BUCKETS   64
#define SEC_CLIENT_ID_MAX  64

typedef struct {
    uint64_t nonce;
    uint64_t expires_at_ms;
    int in_use;
} sec_nonce_entry_t;

typedef struct {
    char client_id[SEC_CLIENT_ID_MAX];
    int tokens;
    uint64_t last_refill_ms;
} sec_rate_bucket_t;

typedef struct {
    sec_nonce_entry_t nonces[SEC_NONCE_CACHE];
    sec_rate_bucket_t buckets[SEC_RATE_BUCKETS];
    uint64_t hmac_rejects;
    uint64_t replay_rejects;
    uint64_t sanity_holds;
    uint64_t rate_drops;
} sec_state_t;

void sec_state_init(sec_state_t *state);
uint64_t sec_monotonic_ms(void);
int sec_load_key_hex(const char *env_name, uint8_t *out_key, size_t key_len);
int sec_generate_nonce(uint64_t *out_nonce);

void sec_compute_hmac_sha256(const uint8_t *key, size_t key_len,
                             const uint8_t *data, size_t data_len,
                             uint8_t out_hmac[SEC_HMAC_LEN]);

int sec_verify_hmac_sha256(sec_state_t *state,
                           const uint8_t *key, size_t key_len,
                           const uint8_t *data, size_t data_len,
                           const uint8_t tag[SEC_HMAC_LEN]);

int sec_validate_nonce(sec_state_t *state, uint64_t nonce,
                       uint64_t now_ms, uint64_t ttl_ms);

int sec_check_rate_limit(sec_state_t *state, const char *client_id,
                         uint64_t now_ms, int max_per_sec);

int sec_check_offset_sanity(sec_state_t *state, double offset_sec,
                            double max_abs_sec, int operator_confirmed);

#endif
