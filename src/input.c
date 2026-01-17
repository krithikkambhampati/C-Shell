#include "../include/shell.h"
#include "../include/input.h"

char* read_input(void) {
    char buffer[MAX_INPUT];
    ssize_t bytes_read;
    size_t total_bytes = 0;

    while (total_bytes < MAX_INPUT - 1) {
        bytes_read = read(STDIN_FILENO, buffer + total_bytes, 1);
        if (bytes_read == 0) {
            // EOF (Ctrl-D)
            return NULL;
        }
        if (bytes_read < 0) {
            // Error on read
            return NULL;
        }
        if (buffer[total_bytes] == '\n') {
            buffer[total_bytes] = '\0';
            return strdup(buffer);
        }
        total_bytes += bytes_read;
    }
    buffer[total_bytes] = '\0';
    return strdup(buffer);
}
