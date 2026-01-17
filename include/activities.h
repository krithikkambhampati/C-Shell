#ifndef ACTIVITIES_H
#define ACTIVITIES_H

#include <sys/types.h>

#define MAX_PROCESSES 1024
#define MAX_NAME_LEN 256

struct process_info {
    pid_t pid;
    char command[MAX_NAME_LEN];
    int stopped; //0 means Runnin;g 1 means Stopped 
    int job_number; 
};

void check_and_print_terminated_processes(void);

void add_process(pid_t pid, const char *cmd);
void update_process_state(pid_t pid, int stopped);
void print_activities(void);
int find_process_index(pid_t pid);
void remove_process_at_index(int idx);
void remove_process(pid_t pid);
void remove_terminated_processes(void);
void kill_all_processes(void);

void add_job_with_number(pid_t pid, const char *cmd, int job_num, int stopped);
int get_most_recent_job(pid_t *pid, char *command);
int get_most_recent_stopped_job(pid_t *pid, char *command);
int get_job_info(int job_number, pid_t *pid, char *command);
int get_job_info_with_status(int job_number, pid_t *pid, char *command, int *stopped);
void remove_job_by_pid(pid_t pid);
void update_job_status(pid_t pid, int stopped);

#endif /* ACTIVITIES_H */