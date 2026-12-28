#ifndef CRISTIAN_H
#define CRISTIAN_H

#include <time.h>
#include "../common/common.h"

long long timespec_to_ns(struct timespec time);

long long calculate_clock_offset_ns(
    long long server_time_ns,
    long long rtt_ns,
    long long local_time_ns
);

#endif

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <time.h>
#include <errno.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <sys/time.h>

#include "../common/common.h"
#include "../synchronization/cristian.h"

#define DEFAULT_SERVER_IP "127.0.0.1"

// Initial simulated client clock is 100ms behind
#define INITIAL_CLOCK_OFFSET_NS (-100LL * 1000000LL)


// Calculate the difference between two monotonic timestamps
long long elapsed_time_ns(
    struct timespec start,
    struct timespec end
)
{
    return timespec_to_ns(end) - timespec_to_ns(start);
}


// Write synchronization results into a file
void save_results(
    int round,
    CristianSample samples[],
    int sample_count,
    int selected_index,
    long long old_offset,
    long long new_offset,
    int complete
)
{
    FILE *file = fopen("results/cristian_results.txt", "a");

    if (file == NULL) {
        perror("Cannot open results file");
        return;
    }

    fprintf(file, "\n====================================\n");
    fprintf(file, "CRISTIAN SYNCHRONIZATION ROUND %d\n", round);
    fprintf(file, "====================================\n");

    fprintf(file, "Successful samples: %d/%d\n",
            sample_count, SAMPLE_COUNT);

    for (int i = 0; i < sample_count; i++) {

        fprintf(file,
                "Sample %d: RTT = %.3f ms, Offset = %+.3f ms\n",
                i + 1,
                samples[i].rtt_ns / 1000000.0,
                samples[i].offset_ns / 1000000.0);
    }

    if (complete) {

        fprintf(file, "\nSelected sample: %d\n",
                selected_index + 1);

        fprintf(file, "Offset before correction: %+.3f ms\n",
                old_offset / 1000000.0);

        fprintf(file, "Offset after correction: %+.3f ms\n",
                new_offset / 1000000.0);

        fprintf(file, "Synchronization: SUCCESS\n");

    } else {

        fprintf(file, "\nSynchronization: INCOMPLETE\n");
        fprintf(file, "Not enough successful samples.\n");
    }

    fprintf(file, "====================================\n");

    fclose(file);
}


// Synchronize simulated clock with the server
int synchronize_clock(
    int client_fd,
    struct sockaddr_in server_addr,
    long long *simulated_offset_ns,
    int round
)
{
    CristianSample samples[SAMPLE_COUNT];

    int sample_count = 0;

    char request[] = TIME_REQUEST;
    char response[BUFFER_SIZE];

    printf("\n====================================\n");
    printf("SYNCHRONIZATION ROUND %d\n", round);
    printf("====================================\n");

    printf("Current simulated clock offset: %+.3f ms\n",
           *simulated_offset_ns / 1000000.0);

    // Collect five successful samples
    while (sample_count < SAMPLE_COUNT) {

        int success = 0;

        // Each sample gets at most three attempts
        for (int attempt = 1;
             attempt <= MAX_ATTEMPTS;
             attempt++) {

            struct timespec t0_mono;
            struct timespec t1_mono;
            struct timespec t1_real;

            struct sockaddr_in reply_addr;
            socklen_t reply_len = sizeof(reply_addr);

            memset(response, 0, sizeof(response));
            memset(&reply_addr, 0, sizeof(reply_addr));

            printf("\nSample %d, attempt %d/%d\n",
                   sample_count + 1,
                   attempt,
                   MAX_ATTEMPTS);

            // Record request sending time using monotonic clock
            if (clock_gettime(CLOCK_MONOTONIC, &t0_mono) < 0) {
                perror("clock_gettime");
                continue;
            }

            // Send request to server
            ssize_t sent = sendto(
                client_fd,
                request,
                strlen(request),
                0,
                (struct sockaddr *)&server_addr,
                sizeof(server_addr)
            );

            if (sent < 0) {
                perror("sendto failed");
                continue;
            }

            // Receive server response
            ssize_t received = recvfrom(
                client_fd,
                response,
                sizeof(response) - 1,
                0,
                (struct sockaddr *)&reply_addr,
                &reply_len
            );

            // Record receipt times immediately after receiving
            if (received >= 0) {

                clock_gettime(CLOCK_MONOTONIC, &t1_mono);
                clock_gettime(CLOCK_REALTIME, &t1_real);
            }

            if (received < 0) {

                if (errno == EAGAIN || errno == EWOULDBLOCK) {
                    printf("Timeout! Server did not respond.\n");
                } else {
                    perror("recvfrom failed");
                }

                printf("Retrying...\n");
                continue;
            }

            response[received] = '\0';

            // Make sure response came from the expected server
            if (reply_addr.sin_addr.s_addr !=
                    server_addr.sin_addr.s_addr ||
                reply_addr.sin_port != server_addr.sin_port) {

                printf("Unexpected response source.\n");
                continue;
            }

            // Parse server timestamp
            long long server_sec;
            long server_nsec;
            char extra;

            int parsed = sscanf(
                response,
                "TIME_RESPONSE %lld %ld %c",
                &server_sec,
                &server_nsec,
                &extra
            );

            if (parsed != 2 ||
                server_nsec < 0 ||
                server_nsec >= 1000000000L) {

                printf("Invalid server response.\n");
                continue;
            }

            // Calculate RTT using monotonic clock
            long long rtt_ns =
                elapsed_time_ns(t0_mono, t1_mono);

            if (rtt_ns < 0) {
                printf("Invalid RTT measurement.\n");
                continue;
            }

            // Convert server timestamp into nanoseconds
            struct timespec server_time;

            server_time.tv_sec = (time_t)server_sec;
            server_time.tv_nsec = server_nsec;

            long long server_time_ns =
                timespec_to_ns(server_time);

            // Get client's local realtime at response receipt
            long long local_time_ns =
                timespec_to_ns(t1_real);

            // Add current simulated clock offset
            long long simulated_local_time_ns =
                local_time_ns + *simulated_offset_ns;

            // Calculate Cristian clock offset
            long long offset_ns =
                calculate_clock_offset_ns(
                    server_time_ns,
                    rtt_ns,
                    simulated_local_time_ns
                );

            // Save sample
            samples[sample_count].rtt_ns = rtt_ns;
            samples[sample_count].offset_ns = offset_ns;
            samples[sample_count].server_time_ns =
                server_time_ns;
            samples[sample_count].local_time_ns =
                simulated_local_time_ns;

            printf("Server timestamp: %lld.%09ld\n",
                   server_sec, server_nsec);

            printf("RTT: %.3f ms\n",
                   rtt_ns / 1000000.0);

            printf("Estimated one-way delay: %.3f ms\n",
                   rtt_ns / 2000000.0);

            printf("Calculated clock offset: %+.3f ms\n",
                   offset_ns / 1000000.0);

            sample_count++;
            success = 1;

            printf("Sample collected successfully.\n");

            break;
        }

        if (!success) {
            printf("\nUnable to collect sample %d after %d attempts.\n",
                   sample_count + 1,
                   MAX_ATTEMPTS);

            break;
        }
    }

    // Check whether all five samples were collected
    if (sample_count != SAMPLE_COUNT) {

        printf("\nSynchronization incomplete.\n");
        printf("Only %d successful samples were collected.\n",
               sample_count);

        save_results(
            round,
            samples,
            sample_count,
            -1,
            *simulated_offset_ns,
            *simulated_offset_ns,
            0
        );

        return 0;
    }

    // Select sample with lowest RTT
    int best_index = 0;

    for (int i = 1; i < SAMPLE_COUNT; i++) {

        if (samples[i].rtt_ns <
            samples[best_index].rtt_ns) {

            best_index = i;
        }
    }

    printf("\n====================================\n");
    printf("FIVE-SAMPLE SELECTION\n");
    printf("====================================\n");

    printf("Selected sample: %d\n", best_index + 1);

    printf("Lowest RTT: %.3f ms\n",
           samples[best_index].rtt_ns / 1000000.0);

    printf("Selected clock offset: %+.3f ms\n",
           samples[best_index].offset_ns / 1000000.0);

    // Apply correction to simulated clock
    long long old_offset = *simulated_offset_ns;

    *simulated_offset_ns += samples[best_index].offset_ns;

    printf("\n====================================\n");
    printf("CLOCK CORRECTION\n");
    printf("====================================\n");

    printf("Offset before correction: %+.3f ms\n",
           old_offset / 1000000.0);

    printf("Correction applied: %+.3f ms\n",
           samples[best_index].offset_ns / 1000000.0);

    printf("Offset after correction: %+.3f ms\n",
           *simulated_offset_ns / 1000000.0);

    printf("Synchronization successful!\n");

    // Save results
    save_results(
        round,
        samples,
        sample_count,
        best_index,
        old_offset,
        *simulated_offset_ns,
        1
    );

    return 1;
}


// Main program
int main(int argc, char *argv[])
{
    const char *server_ip = DEFAULT_SERVER_IP;

    if (argc >= 2) {
        server_ip = argv[1];
    }

    int client_fd;

    struct sockaddr_in server_addr;

    // Create UDP socket
    client_fd = socket(AF_INET, SOCK_DGRAM, 0);

    if (client_fd < 0) {
        perror("Client socket creation failed");
        exit(EXIT_FAILURE);
    }

    // Configure receive timeout
    struct timeval timeout;

    timeout.tv_sec = TIMEOUT_SECONDS;
    timeout.tv_usec = 0;

    if (setsockopt(
            client_fd,
            SOL_SOCKET,
            SO_RCVTIMEO,
            &timeout,
            sizeof(timeout)
        ) < 0) {

        perror("Failed to configure timeout");
        close(client_fd);
        exit(EXIT_FAILURE);
    }

    // Configure server address
    memset(&server_addr, 0, sizeof(server_addr));

    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(SERVER_PORT);

    if (inet_pton(
            AF_INET,
            server_ip,
            &server_addr.sin_addr
        ) != 1) {

        fprintf(stderr, "Invalid server IP address.\n");
        close(client_fd);
        exit(EXIT_FAILURE);
    }

    // Initial simulated clock offset
    long long simulated_offset_ns =
        INITIAL_CLOCK_OFFSET_NS;

    printf("====================================\n");
    printf("   CRISTIAN CLOCK SYNCHRONIZATION\n");
    printf("====================================\n");

    printf("Server IP: %s\n", server_ip);
    printf("Server port: %d\n", SERVER_PORT);

    printf("Initial simulated offset: %.3f ms\n",
           simulated_offset_ns / 1000000.0);

    printf("Synchronization interval: %d seconds\n",
           SYNC_INTERVAL_SECONDS);

    printf("Samples per round: %d\n", SAMPLE_COUNT);
    printf("Maximum attempts per sample: %d\n",
           MAX_ATTEMPTS);

    printf("Timeout: %d second(s)\n", TIMEOUT_SECONDS);

    int round = 1;

    // Schedule synchronization using a monotonic clock
    struct timespec next_run;

    clock_gettime(CLOCK_MONOTONIC, &next_run);

    while (1) {

        // Perform synchronization
        synchronize_clock(
            client_fd,
            server_addr,
            &simulated_offset_ns,
            round
        );

        round++;

        // Schedule the next round 10 seconds after this round started
        next_run.tv_sec += SYNC_INTERVAL_SECONDS;

        struct timespec now;
        clock_gettime(CLOCK_MONOTONIC, &now);

        long long remaining_ns =
            timespec_to_ns(next_run) - timespec_to_ns(now);

        // Wait only if the next scheduled time has not arrived
        if (remaining_ns > 0) {

            struct timespec remaining;

            remaining.tv_sec = remaining_ns / 1000000000LL;
            remaining.tv_nsec = remaining_ns % 1000000000LL;

            while (nanosleep(&remaining, &remaining) < 0 &&
                   errno == EINTR) {
                // Continue waiting after interruption
            }

        } else {

            printf("\nSynchronization took longer than 10 seconds.\n");
            printf("Starting next round immediately.\n");
        }
    }

    close(client_fd);

    return 0;
}