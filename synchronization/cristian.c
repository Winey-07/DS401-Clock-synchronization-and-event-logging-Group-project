#include <time.h>
#include "cristian.h"

// Convert seconds and nanoseconds into total nanoseconds
long long timespec_to_ns(struct timespec time)
{
    return ((long long)time.tv_sec * 1000000000LL)
           + time.tv_nsec;
}

// Calculate Cristian's Algorithm clock offset
long long calculate_clock_offset_ns(
    long long server_time_ns,
    long long rtt_ns,
    long long local_time_ns
)
{
    // Estimate one-way network delay
    long long estimated_delay_ns = rtt_ns / 2;

    // Estimate server time when client receives the response
    long long estimated_server_time_ns =
        server_time_ns + estimated_delay_ns;

    // Calculate the difference between estimated server time
    // and the client's local simulated time
    long long offset_ns =
        estimated_server_time_ns - local_time_ns;

    return offset_ns;
}