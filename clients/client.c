
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <time.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <sys/time.h>

#define SERVER_PORT 8080
#define BUFFER_SIZE 1024
#define SERVER_IP "127.0.0.1"

double get_monotonic_time() {
    struct timespec ts;

    clock_gettime(CLOCK_MONOTONIC, &ts);

    return ts.tv_sec + ts.tv_nsec / 1000000000.0;
}

double get_local_time() {
    struct timespec ts;

    clock_gettime(CLOCK_REALTIME, &ts);

    return ts.tv_sec + ts.tv_nsec / 1000000000.0;
}

int main(void) {

    int client_fd;

    struct sockaddr_in server_addr;

    socklen_t server_len = sizeof(server_addr);

    char buffer[BUFFER_SIZE];

    // 1. Create UDP socket
    client_fd = socket(AF_INET, SOCK_DGRAM, 0);

    if (client_fd < 0) {
        perror("Socket creation failed");
        return 1;
    }

    printf("UDP client created successfully.\n");

    // 2. Configure server address
    memset(&server_addr, 0, sizeof(server_addr));

    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(SERVER_PORT);

    if (inet_pton(AF_INET, SERVER_IP,
                  &server_addr.sin_addr) <= 0) {
        perror("Invalid server IP");
        close(client_fd);
        return 1;
    }

    // 3. Set timeout to 500 milliseconds
    struct timeval timeout;

    timeout.tv_sec = 0;
    timeout.tv_usec = 500000;

    if (setsockopt(client_fd, SOL_SOCKET, SO_RCVTIMEO,
                   &timeout, sizeof(timeout)) < 0) {
        perror("Timeout configuration failed");
        close(client_fd);
        return 1;
    }

    printf("Connected to server address %s:%d\n\n",
           SERVER_IP, SERVER_PORT);

    double best_rtt = 999999.0;
    double best_correction = 0.0;

    int successful_samples = 0;

    // 4. Take 5 successful samples
    for (int sample = 1; sample <= 5; sample++) {

        int received_successfully = 0;

        // Retry up to 3 times
        for (int attempt = 1; attempt <= 3; attempt++) {

            strcpy(buffer, "TIME_REQUEST");

            // Record request sending time
            double t0 = get_monotonic_time();

            ssize_t bytes_sent = sendto(
                client_fd,
                buffer,
                strlen(buffer),
                0,
                (struct sockaddr *)&server_addr,
                server_len
            );

            if (bytes_sent < 0) {
                perror("Send failed");
                continue;
            }

            // Receive server timestamp
            memset(buffer, 0, sizeof(buffer));

            ssize_t bytes_received = recvfrom(
                client_fd,
                buffer,
                sizeof(buffer) - 1,
                0,
                (struct sockaddr *)&server_addr,
                &server_len
            );

            // Record response receiving time
            double t1 = get_monotonic_time();

            if (bytes_received < 0) {
                printf("Sample %d: Timeout, retry %d\n",
                       sample, attempt);
                continue;
            }

            buffer[bytes_received] = '\0';

            // 5. Read server timestamp
            long long seconds;
            long nanoseconds;

            if (sscanf(buffer, "%lld %ld",
                       &seconds, &nanoseconds) != 2
                || nanoseconds < 0
                || nanoseconds >= 1000000000L) {

                printf("Invalid server timestamp\n");
                continue;
            }

            // Convert server time into seconds
            double server_time =
                seconds + nanoseconds / 1000000000.0;

            // Calculate round-trip time
            double rtt = t1 - t0;

            // Cristian's algorithm
            double estimated_server_time =
                server_time + (rtt / 2.0);

            double client_time = get_local_time();

            double correction =
                estimated_server_time - client_time;

            printf("Sample %d successful!\n", sample);

            printf("Server time: %.6f\n", server_time);

            printf("Round-trip time: %.3f ms\n",
                   rtt * 1000.0);

            printf("Estimated clock correction: %.6f seconds\n\n",
                   correction);

            // Select sample with smallest RTT
            if (rtt < best_rtt) {
                best_rtt = rtt;
                best_correction = correction;
            }

            successful_samples++;
            received_successfully = 1;

            break;
        }

        if (!received_successfully) {
            printf("Sample %d failed after 3 attempts.\n\n",
                   sample);
        }
    }

    // 6. Display final results
    printf("========== SYNC RESULT ==========\n");

    printf("Successful samples: %d/5\n",
           successful_samples);

    if (successful_samples > 0) {

        printf("Best RTT: %.3f ms\n",
               best_rtt * 1000.0);

        printf("Clock correction: %.6f seconds\n",
               best_correction);

        printf("Estimated synchronized time: %.6f\n",
               get_local_time() + best_correction);

    } else {

        printf("Synchronization failed.\n");

    }

    printf("=================================\n");

    close(client_fd);

    return 0;
}
