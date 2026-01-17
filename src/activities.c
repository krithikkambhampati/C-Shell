#include "../include/activities.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
#include <errno.h>
#include <signal.h>

static struct process_info process_list[MAX_PROCESSES];
static int process_count = 0;

int find_process_index(pid_t pid) {
    for (int i = 0; i < process_count; ++i) {
        if (process_list[i].pid == pid){
             return i;
        }
    }
    return -1;
}

void remove_process_at_index(int idx) {
    if (idx < 0 || idx >= process_count) {
        return;
    }
    for (int j = idx; j < process_count - 1; ++j) {
        process_list[j] = process_list[j + 1];
    }
    process_count--;
}

void add_process(pid_t pid, const char *cmd) {
    if (pid <= 0) return;
    if (process_count >= MAX_PROCESSES) return;
    //check if aldrawd there
    int existing_idx = find_process_index(pid);
    if (existing_idx != -1) {
        if (cmd && strlen(cmd) > 0) {
            strncpy(process_list[existing_idx].command, cmd, MAX_NAME_LEN - 1);
            process_list[existing_idx].command[MAX_NAME_LEN - 1] = '\0';
        }
        return;
    }
    
    process_list[process_count].pid = pid;
    if (cmd && strlen(cmd) > 0) {
        strncpy(process_list[process_count].command, cmd, MAX_NAME_LEN - 1);
        process_list[process_count].command[MAX_NAME_LEN - 1] = '\0';
    } else {
        strcpy(process_list[process_count].command, "unknown");
    }
    process_list[process_count].stopped = 0;
    process_list[process_count].job_number = 0; // initialise job no.
    process_count++;
}

void add_job_with_number(pid_t pid, const char *cmd, int job_num, int stopped) {
    if (pid <= 0) return;
    if (process_count >= MAX_PROCESSES) return;
    
    int existing_idx = find_process_index(pid);
    if (existing_idx != -1) {
        // Update existing process
        if (cmd && strlen(cmd) > 0) {
            strncpy(process_list[existing_idx].command, cmd, MAX_NAME_LEN - 1);
            process_list[existing_idx].command[MAX_NAME_LEN - 1] = '\0';
        }
        process_list[existing_idx].stopped = stopped;
        process_list[existing_idx].job_number = job_num;
        return;
    }
    
    // add new process.
    process_list[process_count].pid = pid;
    if (cmd && strlen(cmd) > 0) {
        strncpy(process_list[process_count].command, cmd, MAX_NAME_LEN - 1);
        process_list[process_count].command[MAX_NAME_LEN - 1] = '\0';
    } else {
        strcpy(process_list[process_count].command, "unknown");
    }
    process_list[process_count].stopped = stopped;
    process_list[process_count].job_number = job_num;
    process_count++;
}

int get_most_recent_job(pid_t *pid, char *command) {
    int most_recent_job = -1;
    int most_recent_idx = -1;
    
    for (int i = 0; i < process_count; i++) {
        if (process_list[i].job_number > 0) {
            if (most_recent_job == -1 || process_list[i].job_number > most_recent_job) {
                most_recent_job = process_list[i].job_number;
                most_recent_idx = i;
            }
        }
    }
    
    if (most_recent_idx >= 0) {
        *pid = process_list[most_recent_idx].pid;
        strcpy(command, process_list[most_recent_idx].command);
        return most_recent_job;
    }
    
    return -1;
}

int get_most_recent_stopped_job(pid_t *pid, char *command) {
    int most_recent_job = -1;
    int most_recent_idx = -1;
    
    for (int i = 0; i < process_count; i++) {
        if (process_list[i].job_number > 0 && process_list[i].stopped) {
            if (most_recent_job == -1 || process_list[i].job_number > most_recent_job) {
                most_recent_job = process_list[i].job_number;
                most_recent_idx = i;
            }
        }
    }
    
    if (most_recent_idx >= 0) {
        *pid = process_list[most_recent_idx].pid;
        strcpy(command, process_list[most_recent_idx].command);
        return most_recent_job;
    }
    
    return -1;
}

int get_job_info(int job_number, pid_t *pid, char *command) {
    for (int i = 0; i < process_count; i++) {
        if (process_list[i].job_number == job_number) {
            *pid = process_list[i].pid;
            strcpy(command, process_list[i].command);
            return 1; 
        }
    }
    return 0; 
}

int get_job_info_with_status(int job_number, pid_t *pid, char *command, int *stopped) {
    for (int i = 0; i < process_count; i++) {
        if (process_list[i].job_number == job_number) {
            *pid = process_list[i].pid;
            strcpy(command, process_list[i].command);
            *stopped = process_list[i].stopped;
            return 1; 
        }
    }
    return 0; 
}

void remove_job_by_pid(pid_t pid) {
    int idx = find_process_index(pid);
    if (idx >= 0) {
        remove_process_at_index(idx);
    }
}

void update_job_status(pid_t pid, int stopped) {
    int idx = find_process_index(pid);
    if (idx >= 0) {
        process_list[idx].stopped = stopped;
    }
}

void update_process_state(pid_t pid, int stopped) {
    int idx = find_process_index(pid);
    if (idx >= 0) {
        process_list[idx].stopped = stopped ? 1 : 0;
    }
}

void remove_process(pid_t pid) {
    int idx = find_process_index(pid);
    if (idx >= 0) {
        remove_process_at_index(idx);
    }
}

void remove_terminated_processes(void) {
    int status;
    pid_t pid;

    int waitflags = WNOHANG | WUNTRACED;
#ifdef WCONTINUED
    waitflags |= WCONTINUED;
#endif
    
    while ((pid = waitpid(-1, &status, waitflags)) > 0) {
        int idx = find_process_index(pid);
        if (idx == -1) {
            continue;
        }

        if (WIFEXITED(status) || WIFSIGNALED(status)) {
            remove_process_at_index(idx);
        } else if (WIFSTOPPED(status)) {
            process_list[idx].stopped = 1;
#ifdef WCONTINUED
        } else if (WIFCONTINUED(status)) {
            process_list[idx].stopped = 0;
#endif
        }
    }
    if (pid == -1 && errno != ECHILD) {
        // Error handling - could log this if needed
    }
}

static int compare_processes(const void *a, const void *b) {
    const struct process_info *p1 = a;
    const struct process_info *p2 = b;
    return strcmp(p1->command, p2->command);
}

void check_and_print_terminated_processes(void) {
    int status;

    
    for (int i = 0; i < process_count; i++) {
        pid_t result = waitpid(process_list[i].pid, &status, WNOHANG | WUNTRACED);
        if (result > 0) {
            char buffer[256];
            int len;
            
            if (WIFEXITED(status) && WEXITSTATUS(status) == 0) {
                if (process_list[i].job_number > 0) {
                    len = snprintf(buffer, sizeof(buffer), "%s & with pid %d exited normally\n",
                                   process_list[i].command, process_list[i].pid);
                } else {
                    len = snprintf(buffer, sizeof(buffer), "%s with pid %d exited normally\n",
                                   process_list[i].command, process_list[i].pid);
                }
                write(STDOUT_FILENO, buffer, len);
                remove_process_at_index(i);
                i--;
                
            } else if (WIFEXITED(status) || WIFSIGNALED(status)) {
                // For background jobs, include & in the message
                if (process_list[i].job_number > 0) {
                    len = snprintf(buffer, sizeof(buffer), "%s & with pid %d exited abnormally\n",
                                   process_list[i].command, process_list[i].pid);
                } else {
                    len = snprintf(buffer, sizeof(buffer), "%s with pid %d exited abnormally\n",
                                   process_list[i].command, process_list[i].pid);
                }
                write(STDOUT_FILENO, buffer, len);
                remove_process_at_index(i);
                i--; // Adjust index since we removed an element
                
            } else if (WIFSTOPPED(status)) {
                // Don't print here - the signal handler should handle this
                process_list[i].stopped = 1;
#ifdef WCONTINUED
            } else if (WIFCONTINUED(status)) {
                len = snprintf(buffer, sizeof(buffer), "%s with pid %d continued\n",
                               process_list[i].command, process_list[i].pid);
                write(STDOUT_FILENO, buffer, len);
                process_list[i].stopped = 0;
#endif
            }
        } else if (result == -1 && errno == ECHILD) {
            // Process no longer exists, remove it
            remove_process_at_index(i);
            i--; // Adjust index since we removed an element
        }
    }
}

void print_activities(void) {
    if (process_count == 0) return;

    // Create a temporary array for sorting
    struct process_info temp_list[MAX_PROCESSES];
    for (int i = 0; i < process_count; i++) {
        temp_list[i] = process_list[i];
    }

    // Sort by command name
    qsort(temp_list, process_count, sizeof(struct process_info), compare_processes);

    // Print sorted activities
    for (int i = 0; i < process_count; ++i) {
        printf("[%d] : %s - %s\n",
               (int)temp_list[i].pid,
               temp_list[i].command,
               temp_list[i].stopped ? "Stopped" : "Running");
    }
}

void kill_all_processes(void) {
    for (int i = 0; i < process_count; i++) {
        // For stopped processes, continue them first, then kill
        if (process_list[i].stopped) {
            kill(process_list[i].pid, SIGCONT);
        }
        kill(process_list[i].pid, SIGKILL);
    }
    process_count = 0;
}
