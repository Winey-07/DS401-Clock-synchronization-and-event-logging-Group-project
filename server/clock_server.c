
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <time.h>
#include <arpa/inet.h>
#include <sys/socket.h>

#define PORT 8080
#define BUFFER_SIZE 1024

int main(void) {

    int server_fd;
    struct sockaddr_in server_addr;
    struct sockaddr_in client_addr;

    socklen_t client_len = sizeof(client_addr);

    char buffer[BUFFER_SIZE];

    // 1. Create UDP socket
    server_fd = socket(AF_INET, SOCK_DGRAM, 0);

    if (server_fd < 0) {
        perror("Socket creation failed");
        exit(EXIT_FAILURE);
    }

    printf("UDP socket created successfully.\n");

    // 2. Configure server address
    memset(&server_addr, 0, sizeof(server_addr));

    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = INADDR_ANY;
    server_addr.sin_port = htons(PORT);

    // 3. Bind socket to port
    if (bind(server_fd,
             (struct sockaddr *)&server_addr,
             sizeof(server_addr)) < 0) {

        perror("Bind failed");
        close(server_fd);
        exit(EXIT_FAILURE);
    }

    printf("UDP Time Server started.\n");
    printf("Listening on port %d...\n\n", PORT);

    // 4. Wait for client requests
    while (1) {

        memset(buffer, 0, sizeof(buffer));
        client_len = sizeof(client_addr);

        ssize_t bytes_received = recvfrom(
            server_fd,
            buffer,
            sizeof(buffer) - 1,
            0,
            (struct sockaddr *)&client_addr,
            &client_len
        );

        if (bytes_received < 0) {
            perror("Receive failed");
            continue;
        }

        buffer[bytes_received] = '\0';

        printf("Request received from %s:%d\n",
               inet_ntoa(client_addr.sin_addr),
               ntohs(client_addr.sin_port));

        // 5. Validate request
        if (strcmp(buffer, "TIME_REQUEST") != 0) {

            printf("Invalid request received.\n\n");
            continue;
        }

        // 6. Get server timestamp
        struct timespec server_time;

        if (clock_gettime(CLOCK_REALTIME, &server_time) < 0) {
            perror("clock_gettime failed");
            continue;
        }

        // 7. Prepare timestamp response
        char response[100];

        snprintf(
            response,
            sizeof(response),
            "%lld %ld",
            (long long)server_time.tv_sec,
            server_time.tv_nsec
        );

        // 8. Send timestamp to client
        ssize_t bytes_sent = sendto(
            server_fd,
            response,
            strlen(response) + 1,
            0,
            (struct sockaddr *)&client_addr,
            client_len
        );

        if (bytes_sent < 0) {
            perror("Send failed");
        } else {

            printf("Server timestamp: %s\n", response);
            printf("Time response sent successfully.\n\n");
        }
    }

    close(server_fd);

    return 0;
}
