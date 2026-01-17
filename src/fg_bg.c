#include "../include/fg_bg.h"
#include "../include/activities.h"
#include "../include/signals.h"
#include <signal.h>
#include <sys/wait.h>
#include <termios.h>
#include <errno.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <stdio.h>

extern int next_job_number;  // From command.c

void execute_fg(ParsedCommand cmd) {
    // Clean up any terminated processes first
    remove_terminated_processes();
    
    int target_job = -1;
    pid_t target_pid = 0;
    char target_command[MAX_NAME_LEN] = "";
    
    if (cmd.count == 1) {
        target_job = get_most_recent_job(&target_pid, target_command);
    } else if (cmd.count == 2) {
        char *endptr;
        long job_num = strtol(cmd.tokens[1], &endptr, 10);
        
        if (*endptr != '\0' || job_num <= 0) {
            write(STDERR_FILENO, "Invalid job number\n", 19);
            return;
        }
        
        target_job = (int)job_num;
        if (!get_job_info(target_job, &target_pid, target_command)) {
            write(STDERR_FILENO, "No such job\n", 12);
            return;
        }
    } else {
        write(STDERR_FILENO, "Usage: fg [job_number]\n", 23);
        return;
    }
    
    if (target_job == -1 || target_pid <= 0) {
        write(STDERR_FILENO, "No such job\n", 12);
        return;
    }
    
    write(STDOUT_FILENO, target_command, strlen(target_command));
    write(STDOUT_FILENO, "\n", 1);
    
    if (kill(-target_pid, SIGCONT) == -1) {
        if (errno == ESRCH) {
            write(STDERR_FILENO, "No such job\n", 12);
            remove_job_by_pid(target_pid);
            return;
        }
    }
    
    // Set up foreground process tracking
    set_foreground_pgid(target_pid);
    set_foreground_command(target_command);
    
    // Give terminal control to the process group
    if (isatty(STDIN_FILENO)) {
        tcsetpgrp(STDIN_FILENO, target_pid);
    }
    
    // Update job status to show it's now running in foreground
    // Don't remove from activities list - just update status
    update_job_status(target_pid, 0);  // 0 = running
    // Wait for the job to complete or stop
    int status;
    pid_t wait_result;
    
    while (1) {
        wait_result = waitpid(-target_pid, &status, WUNTRACED);
        if (wait_result > 0) {
            // Child status changed
            break;
        } else if (wait_result == -1) {
            if (errno == EINTR) {
                continue;
            } else {
                break;
            }
        }
    }
    
    // Take back terminal control
    if (isatty(STDIN_FILENO)) {
        tcsetpgrp(STDIN_FILENO, getpgrp());
    }
    
    if (wait_result > 0) {
        if (WIFSTOPPED(status)) {
            // Job was stopped, update its status
            update_job_status(wait_result, 1);  // 1 = stopped
            
            char buffer[128];
            int len = snprintf(buffer, sizeof(buffer), "[%d] Stopped %s\n", 
                              target_job, target_command);
            write(STDOUT_FILENO, buffer, len);
        } else if (WIFEXITED(status) || WIFSIGNALED(status)) {
            // Job terminated, remove it from activities
            remove_job_by_pid(wait_result);
        }
    }
    
    // Clear foreground tracking
    set_foreground_pgid(0);
    set_foreground_command(NULL);
}

void execute_bg(ParsedCommand cmd) {
    // Clean up any terminated processes first
    remove_terminated_processes();
    
    int target_job = -1;
    pid_t target_pid = 0;
    char target_command[MAX_NAME_LEN] = "";
    int is_stopped = 0;
    
    if (cmd.count == 1) {
        // No job number provided - use most recently stopped job
        target_job = get_most_recent_stopped_job(&target_pid, target_command);
        is_stopped = 1;  // We specifically looked for a stopped job
    } else if (cmd.count == 2) {
        // Job number provided
        char *endptr;
        long job_num = strtol(cmd.tokens[1], &endptr, 10);
        
        if (*endptr != '\0' || job_num <= 0) {
            write(STDERR_FILENO, "Invalid job number\n", 19);
            return;
        }
        
        target_job = (int)job_num;
        if (!get_job_info_with_status(target_job, &target_pid, target_command, &is_stopped)) {
            write(STDERR_FILENO, "No such job\n", 12);
            return;
        }
    } else {
        write(STDERR_FILENO, "Usage: bg [job_number]\n", 23);
        return;
    }
    
    if (target_job == -1 || target_pid <= 0) {
        write(STDERR_FILENO, "No such job\n", 12);
        return;
    }
    
    if (!is_stopped) {
        write(STDERR_FILENO, "Job already running\n", 20);
        return;
    }
    
    // Send SIGCONT to resume the job
    if (kill(-target_pid, SIGCONT) == -1) {
        if (errno == ESRCH) {
            write(STDERR_FILENO, "No such job\n", 12);
            remove_job_by_pid(target_pid);
            return;
        }
        write(STDERR_FILENO, "Failed to resume job\n", 21);
        return;
    }
    // Update job status to running
    update_job_status(target_pid, 0);  // 0 = running
    
    // Print resume message
    char buffer[128];
    int len = snprintf(buffer, sizeof(buffer), "[%d] %s &\n", 
                      target_job, target_command);
    write(STDOUT_FILENO, buffer, len);
}