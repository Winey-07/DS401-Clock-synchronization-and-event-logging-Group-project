#ifndef COMMON_H
#define COMMON_H

#include <stdint.h>

#define SERVER_PORT 8080

#define BUFFER_SIZE 1024

#define TIME_REQUEST "TIME_REQUEST"

#define TIME_RESPONSE "TIME_RESPONSE"

#define SAMPLE_COUNT 5

#define MAX_ATTEMPTS 3

#define TIMEOUT_SECONDS 1

#define SYNC_INTERVAL_SECONDS 10

// Stores information about one synchronization sample
typedef struct {

    long long rtt_ns;

    long long offset_ns;

    long long server_time_ns;

    long long local_time_ns;

} CristianSample;

#endif