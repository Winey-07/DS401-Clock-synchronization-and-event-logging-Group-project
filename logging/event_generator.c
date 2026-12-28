#define _POSIX_C_SOURCE 200809L

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/socket.h>

#define COLLECTOR_PORT 8081
#define BUFFER_SIZE 1024

int main(int argc, char *argv[]) {
    int sockfd;
    struct sockaddr_in collector_addr;
    char message[BUFFER_SIZE];

    // Default node name and collector address
    const char *node_name = (argc >= 2) ? argv[1] : "NodeA";
    const char *collector_ip = (argc >= 3) ? argv[2] : "127.0.0.1";

    // Create UDP socket
    sockfd = socket(AF_INET, SOCK_DGRAM, 0);

    if (sockfd < 0) {
        perror("Socket creation failed");
        return EXIT_FAILURE;
    }

    // Configure collector address
    memset(&collector_addr, 0, sizeof(collector_addr));
    collector_addr.sin_family = AF_INET;
    collector_addr.sin_port = htons(COLLECTOR_PORT);

    if (inet_pton(AF_INET, collector_ip,
                  &collector_addr.sin_addr) != 1) {
        fprintf(stderr, "Invalid collector IP address.\n");
        close(sockfd);
        return EXIT_FAILURE;
    }

    // Example events
    const char *descriptions[] = {
        "User logged in",
        "File uploaded",
        "User logged out"
    };

    int total_events = 3;

    printf("Event Generator started.\n");
    printf("Node: %s\n", node_name);
    printf("Collector: %s:%d\n\n",
           collector_ip, COLLECTOR_PORT);

    for (int i = 0; i < total_events; i++) {
        struct timespec event_time;

        // Get local system timestamp
        if (clock_gettime(CLOCK_REALTIME, &event_time) < 0) {
            perror("clock_gettime failed");
            close(sockfd);
            return EXIT_FAILURE;
        }

        // Create event message
        int length = snprintf(
            message,
            sizeof(message),
            "EVENT|%s|%lld|%ld|%s",
            node_name,
            (long long)event_time.tv_sec,
            event_time.tv_nsec,
            descriptions[i]
        );

        if (length < 0 || length >= (int)sizeof(message)) {
            fprintf(stderr, "Event message is too large.\n");
            close(sockfd);
            return EXIT_FAILURE;
        }

        // Send event to collector
        ssize_t bytes_sent = sendto(
            sockfd,
            message,
            (size_t)length,
            0,
            (struct sockaddr *)&collector_addr,
            sizeof(collector_addr)
        );

        if (bytes_sent < 0) {
            perror("Event sending failed");
            close(sockfd);
            return EXIT_FAILURE;
        }

        printf("Event sent: %s\n", message);

        // Wait one second before next event
        if (i < total_events - 1) {
            struct timespec delay = {1, 0};
            nanosleep(&delay, NULL);
        }
    }

    printf("\nAll events sent successfully.\n");

    close(sockfd);
    return EXIT_SUCCESS;
}
