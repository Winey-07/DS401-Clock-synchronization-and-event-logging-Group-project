
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <time.h>
#include <arpa/inet.h>
#include <sys/socket.h>

#define PORT 8080
#define BUFFER_SIZE 1024

int main() {

    int server_fd;
    int client_fd;

    struct sockaddr_in server_addr;
    struct sockaddr_in client_addr;

    socklen_t client_len = sizeof(client_addr);

    char buffer[BUFFER_SIZE];

    // 1. Create TCP socket
    server_fd = socket(AF_INET, SOCK_STREAM, 0);

    if (server_fd < 0) {
        perror("Socket creation failed");
        exit(EXIT_FAILURE);
    }

    printf("Socket created successfully.\n");

    // Allow reuse of the server port
    int opt = 1;

    if (setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR,
                   &opt, sizeof(opt)) < 0) {
        perror("setsockopt failed");
        close(server_fd);
        exit(EXIT_FAILURE);
    }

    // 2. Configure server address
    memset(&server_addr, 0, sizeof(server_addr));

    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = INADDR_ANY;
    server_addr.sin_port = htons(PORT);

    // 3. Bind socket to port
    if (bind(server_fd, (struct sockaddr *)&server_addr,
             sizeof(server_addr)) < 0) {

        perror("Bind failed");
        close(server_fd);
        exit(EXIT_FAILURE);
    }

    printf("Server bound to port %d.\n", PORT);

    // 4. Listen for incoming connections
    if (listen(server_fd, 10) < 0) {

        perror("Listen failed");
        close(server_fd);
        exit(EXIT_FAILURE);
    }

    printf("Time server is running...\n");
    printf("Waiting for clients...\n\n");

    // 5. Accept and handle clients
    while (1) {

        client_fd = accept(
            server_fd,
            (struct sockaddr *)&client_addr,
            &client_len
        );

        if (client_fd < 0) {
            perror("Accept failed");
            continue;
        }

        printf("Client connected: %s\n",
               inet_ntoa(client_addr.sin_addr));

        memset(buffer, 0, sizeof(buffer));

        // 6. Receive client request
        ssize_t bytes_received = recv(
            client_fd,
            buffer,
            sizeof(buffer) - 1,
            0
        );

        if (bytes_received <= 0) {
            printf("Client disconnected or request failed.\n");
            close(client_fd);
            continue;
        }

        buffer[bytes_received] = '\0';

        printf("Client request: %s\n", buffer);

        // 7. Get current server time
        time_t current_time = time(NULL);

        struct tm *time_info = localtime(&current_time);

        char time_string[100];

        strftime(
            time_string,
            sizeof(time_string),
            "%Y-%m-%d %H:%M:%S",
            time_info
        );

        // 8. Send server time to client
        if (send(client_fd, time_string,
                 strlen(time_string), 0) < 0) {

            perror("Send failed");

        } else {

            printf("Time sent to client: %s\n\n", time_string);
        }

        // 9. Close client connection
        close(client_fd);
    }

    // Close server socket
    close(server_fd);

    return 0;
}
