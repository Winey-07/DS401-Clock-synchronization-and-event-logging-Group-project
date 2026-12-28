#ifndef EVENT_PROTOCOL_H
#define EVENT_PROTOCOL_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* =========================================
   EVENT PROTOCOL - MEMBER 3
   Shared EVENT message definitions
   ========================================= */

/* Protocol constants */
#define EVENT_MESSAGE_TYPE "EVENT"

#define EVENT_MAX_NODE 32
#define EVENT_MAX_DESCRIPTION 256
#define EVENT_BUFFER_SIZE 1024

#if defined(__GNUC__) || defined(__clang__)
#define EVENT_UNUSED __attribute__((unused))
#else
#define EVENT_UNUSED
#endif

/* Event data structure */
typedef struct {
    char node[EVENT_MAX_NODE];
    long long seconds;
    long nanoseconds;
    char description[EVENT_MAX_DESCRIPTION];
} Event;

/*
 * EVENT message format:
 *
 * EVENT|NodeA|seconds|nanoseconds|description
 *
 * Example:
 * EVENT|NodeA|1798452123|333586000|User logged in
 */

/* Build an EVENT message */
EVENT_UNUSED static inline int event_format(
    char *buffer,
    size_t buffer_size,
    const Event *event
) {
    if (buffer == NULL || event == NULL || buffer_size == 0) {
        return -1;
    }

    if (event->node[0] == '\0' ||
        event->description[0] == '\0' ||
        event->seconds < 0 ||
        event->nanoseconds < 0 ||
        event->nanoseconds >= 1000000000L ||
        strchr(event->node, '|') != NULL ||
        strchr(event->description, '|') != NULL) {
        return -1;
    }

    int length = snprintf(
        buffer,
        buffer_size,
        "%s|%s|%lld|%ld|%s",
        EVENT_MESSAGE_TYPE,
        event->node,
        event->seconds,
        event->nanoseconds,
        event->description
    );

    if (length < 0 || (size_t)length >= buffer_size) {
        return -1;
    }

    return length;
}

/* Parse an EVENT message */
EVENT_UNUSED static inline int event_parse(
    const char *message,
    Event *event
) {
    if (message == NULL || event == NULL) {
        return -1;
    }

    char type[16];
    memset(event, 0, sizeof(Event));

    int fields = sscanf(
        message,
        "%15[^|]|%31[^|]|%lld|%ld|%255[^\n]",
        type,
        event->node,
        &event->seconds,
        &event->nanoseconds,
        event->description
    );

    if (fields != 5) {
        return -1;
    }

    size_t desc_len = strlen(event->description);
    if (desc_len > 0 && event->description[desc_len - 1] == '\r') {
        event->description[desc_len - 1] = '\0';
    }

    if (strcmp(type, EVENT_MESSAGE_TYPE) != 0 ||
        event->node[0] == '\0' ||
        event->description[0] == '\0' ||
        event->seconds < 0 ||
        event->nanoseconds < 0 ||
        event->nanoseconds >= 1000000000L ||
        strchr(event->description, '|') != NULL) {
        return -1;
    }

    return 0;
}

#endif
