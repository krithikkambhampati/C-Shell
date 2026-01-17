#include "../include/ping.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <errno.h>
#include <sys/types.h>

void execute_ping(ParsedCommand cmd) {
    if (cmd.count != 3) {
        write(STDERR_FILENO, "Usage: ping <pid> <signal_number>\n", 34);
        return;
    }
    
    char *endptr;
    long pid_long = strtol(cmd.tokens[1], &endptr, 10);
    
    if (*endptr != '\0' || pid_long <= 0) {
        write(STDERR_FILENO, "Invalid PID\n", 12);
        return;
    }
    
    pid_t pid = (pid_t) pid_long;
    
    long signal_long = strtol(cmd.tokens[2], &endptr, 10);
    
    if (*endptr != '\0') {
        write(STDERR_FILENO, "Invalid syntax!\n", 16);  
        return;
    }
    
    int signal_number = (int)(signal_long % 32);
    if (kill(pid, signal_number) == -1) {
        if (errno == ESRCH || errno == EPERM) {
            write(STDERR_FILENO, "No such process found\n", 22);
        } else {
            write(STDERR_FILENO, "Failed to send signal\n", 22);
        }
        return;
    }
    char buffer[128];
    int len = snprintf(buffer, sizeof(buffer), 
                      "Sent signal %ld to process with pid %d\n", 
                      signal_long, pid);
    write(STDOUT_FILENO, buffer, len);
}