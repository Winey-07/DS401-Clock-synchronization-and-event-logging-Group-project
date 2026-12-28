#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <signal.h>
#include <errno.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/socket.h>

#define COLLECTOR_PORT 8081
#define BUFFER_SIZE 1024
#define MAX_EVENTS 1000

typedef struct {
    char node[32];
    long long seconds;
    long nanoseconds;
    char description[256];
} Event;

static Event events[MAX_EVENTS];
static int event_count = 0;
static volatile sig_atomic_t running = 1;

void handle_signal(int signal_number) {
    (void)signal_number;
    running = 0;
}

int compare_events(const void *a, const void *b) {
    const Event *event_a = a;
    const Event *event_b = b;

    if (event_a->seconds < event_b->seconds) return -1;
    if (event_a->seconds > event_b->seconds) return 1;

    if (event_a->nanoseconds < event_b->nanoseconds) return -1;
    if (event_a->nanoseconds > event_b->nanoseconds) return 1;

    return 0;
}

void print_timeline(void) {
    qsort(events, event_count, sizeof(Event), compare_events);

    printf("\n========== MERGED EVENT TIMELINE ==========\n");

    for (int i = 0; i < event_count; i++) {
        printf("%2d. [%lld.%09ld] %-10s | %s\n",
               i + 1,
               events[i].seconds,
               events[i].nanoseconds,
               events[i].node,
               events[i].description);
    }

    printf("========== TOTAL EVENTS: %d ==========\n", event_count);
}

int main(void) {
    int server_fd;
    struct sockaddr_in server_addr;
    struct sockaddr_in client_addr;
    socklen_t client_len;
    char buffer[BUFFER_SIZE];

    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = handle_signal;
    sigemptyset(&sa.sa_mask);
    sigaction(SIGINT, &sa, NULL);

    server_fd = socket(AF_INET, SOCK_DGRAM, 0);

    if (server_fd < 0) {
        perror("Socket creation failed");
        return EXIT_FAILURE;
    }

    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = htonl(INADDR_ANY);
    server_addr.sin_port = htons(COLLECTOR_PORT);

    if (bind(server_fd,
             (struct sockaddr *)&server_addr,
             sizeof(server_addr)) < 0) {
        perror("Bind failed");
        close(server_fd);
        return EXIT_FAILURE;
    }

    printf("UDP Log Collector started.\n");
    printf("Listening on port %d...\n", COLLECTOR_PORT);
    printf("Press Ctrl+C to stop and display the timeline.\n\n");

    while (running) {
        memset(buffer, 0, sizeof(buffer));
        client_len = sizeof(client_addr);

        ssize_t received = recvfrom(
            server_fd,
            buffer,
            sizeof(buffer) - 1,
            0,
            (struct sockaddr *)&client_addr,
            &client_len
        );

        if (received < 0) {
            if (errno == EINTR) {
                break;
            }
            perror("Receive failed");
            continue;
        }

        buffer[received] = '\0';

        Event event;

        int fields = sscanf(
            buffer,
            "EVENT|%31[^|]|%lld|%ld|%255[^\n]",
            event.node,
            &event.seconds,
            &event.nanoseconds,
            event.description
        );

        if (fields != 4 ||
            event.nanoseconds < 0 ||
            event.nanoseconds >= 1000000000L) {
            printf("Rejected invalid event: %s\n", buffer);
            continue;
        }

        if (event_count >= MAX_EVENTS) {
            printf("Event storage is full. Event rejected.\n");
            continue;
        }

        events[event_count++] = event;

        printf("Received event from %s: %s\n",
               event.node, event.description);
    }

    close(server_fd);

    print_timeline();

    return EXIT_SUCCESS;
}
