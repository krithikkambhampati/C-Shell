#define _POSIX_C_SOURCE 200809L

#include "../include/shell.h"
#include <sys/types.h>
#include <signal.h>
#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <termios.h>
#include "../include/signals.h"
#include "../include/activities.h"

static pid_t current_fg_pgid = 0;
static char current_fg_command[256] = "";
extern int next_job_number;  // Declared in command.c

// Signal flags - use volatile sig_atomic_t for signal safety
static volatile sig_atomic_t sigint_received = 0;
static volatile sig_atomic_t sigtstp_received = 0;

void set_foreground_pgid(pid_t pgid) {
    current_fg_pgid = pgid;
}

void set_foreground_command(const char *cmd) {
    if (cmd) {
        strncpy(current_fg_command, cmd, sizeof(current_fg_command) - 1);
        current_fg_command[sizeof(current_fg_command) - 1] = '\0';
    } else {
        current_fg_command[0] = '\0';
    }
}

void sigint_handler(int sig) {
    (void)sig;
    if (current_fg_pgid > 0) {
        // Send SIGINT to the foreground process group
        kill(-current_fg_pgid, SIGINT);
    } else {
        // No foreground process, set flag and write newline
        sigint_received = 1;
        write(STDOUT_FILENO, "\n", 1);
    }
}
void sigtstp_handler(int sig) {
    (void)sig;
    
    if (current_fg_pgid > 0) {
        kill(-current_fg_pgid, SIGTSTP);


        if (isatty(STDIN_FILENO)) {
            tcsetpgrp(STDIN_FILENO, getpgrp());
        }

        sigtstp_received = 1;
    } else {
        sigtstp_received = 1;
        write(STDOUT_FILENO, "\n", 1);
    }
}
int check_signals(void) {
    if (sigint_received) {
        sigint_received = 0;
        return 1; 
    }
    if (sigtstp_received) {
        sigtstp_received = 0;
        return 2; 
    }
    return 0; 
}

int process_pending_signals(void) {
    return check_signals();
}

void setup_signal_handlers(void) {

    struct sigaction sa_int, sa_tstp;

    // Set up SIGINT handler - NO SA_RESTART so it interrupts read()
    sa_int.sa_handler = sigint_handler;
    sigemptyset(&sa_int.sa_mask);
    sa_int.sa_flags = 0;  // No SA_RESTART - we want to interrupt system calls
    sigaction(SIGINT, &sa_int, NULL);

    // Set up SIGTSTP handler - NO SA_RESTART so it interrupts read()
    sa_tstp.sa_handler = sigtstp_handler;
    sigemptyset(&sa_tstp.sa_mask);
    sa_tstp.sa_flags = 0;  // No SA_RESTART - we want to interrupt system calls
    sigaction(SIGTSTP, &sa_tstp, NULL);

    // Ignore SIGTTOU and SIGTTIN to prevent shell from stopping
    signal(SIGTTOU, SIG_IGN);
    signal(SIGTTIN, SIG_IGN);
}

int handle_eof(char *input) {
    if (input == NULL) {
        write(STDOUT_FILENO, "logout\n", 7);
        remove_terminated_processes();
        kill_all_processes();
        struct timespec ts = {0, 100000000L};
        nanosleep(&ts, NULL);
        exit(0);
    }
    return 0;
}
