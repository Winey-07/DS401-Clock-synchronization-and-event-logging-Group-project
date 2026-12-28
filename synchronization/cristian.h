#ifndef CRISTIAN_H
#define CRISTIAN_H  

#include "../common/common.h"

long long timespec_to_ns(struct timespec time);

long long calculate_clock_offset_ns(
    long long server_time_ns,
    long long rtt_ns,
    long long local_time_ns
);

#endif