#include "security.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

int main(void) {
    sec_state_t st;
    sec_state_init(&st);

    uint8_t key[SEC_KEY_LEN];
    assert(sec_load_key_hex("CLOCK_HMAC_KEY", key, sizeof(key)) == 0);

    const char *payload = "nonce=12345|server_time=1760000000000";
    uint8_t tag[SEC_HMAC_LEN];
    sec_compute_hmac_sha256(key, sizeof(key), (const uint8_t *)payload, strlen(payload), tag);

    assert(sec_verify_hmac_sha256(&st, key, sizeof(key), (const uint8_t *)payload, strlen(payload), tag) == 1);

    uint8_t forged[SEC_HMAC_LEN];
    memcpy(forged, tag, sizeof(forged));
    forged[0] ^= 0xFF;
    assert(sec_verify_hmac_sha256(&st, key, sizeof(key), (const uint8_t *)payload, strlen(payload), forged) == 0);

    uint64_t now = sec_monotonic_ms();
    assert(sec_validate_nonce(&st, 999001ULL, now, 5000ULL) == 1);
    assert(sec_validate_nonce(&st, 999001ULL, now + 100ULL, 5000ULL) == 0);

    assert(sec_check_offset_sanity(&st, 6.5, 5.0, 0) == 0);
    assert(sec_check_offset_sanity(&st, 6.5, 5.0, 1) == 1);

    int allowed = 0;
    for (int i = 0; i < 10; i++) {
        allowed += sec_check_rate_limit(&st, "node-a", now + 2000ULL, 5);
    }
    assert(allowed == 5);

    printf("PASS hmac_rejects=%llu replay_rejects=%llu sanity_holds=%llu rate_drops=%llu\n",
           (unsigned long long)st.hmac_rejects,
           (unsigned long long)st.replay_rejects,
           (unsigned long long)st.sanity_holds,
           (unsigned long long)st.rate_drops);
    return 0;
}
