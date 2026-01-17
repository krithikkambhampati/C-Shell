#include "../include/command.h"
#include "../include/execute.h"
#include "../include/hop.h"
#include "../include/reveal.h"
#include "../include/log.h"
#include "../include/ping.h" 
#include "../include/pipeline.h"
#include "../include/fg_bg.h"
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/wait.h>
#include "../include/activities.h"
#include "../include/signals.h"
#include <termios.h>
#include <errno.h>

int next_job_number = 1;

static int setup_redirection(char *input_file, char *output_file, int output_append, int *saved_stdin, int *saved_stdout) {
    *saved_stdin = -1;
    *saved_stdout = -1;
    
    if (input_file) {
        int fd = open(input_file, O_RDONLY);
        if (fd == -1) {
            write(STDERR_FILENO, "No such file or directory\n", 26);
            return 0;  
        }
        *saved_stdin = dup(STDIN_FILENO); 
        if (*saved_stdin == -1) {
            close(fd);
            return 0;
        }
        dup2(fd, STDIN_FILENO);
        close(fd);
    }
    
    if (output_file) {
        int flags = O_WRONLY | O_CREAT | (output_append ? O_APPEND : O_TRUNC);
        int fd = open(output_file, flags, 0644);
        if (fd == -1) {
            if (errno == EACCES || errno == EPERM) {
                write(STDERR_FILENO, "Unable to create file for writing\n", 34);
            } else {
                write(STDERR_FILENO, "Unable to create file for writing\n", 34);
            }
            if (*saved_stdin != -1) {
                dup2(*saved_stdin, STDIN_FILENO);
                close(*saved_stdin);
                *saved_stdin = -1;
            }
            return 0;  
        }
        *saved_stdout = dup(STDOUT_FILENO);  
        if (*saved_stdout == -1) {
            close(fd);
            if (*saved_stdin != -1) {
                dup2(*saved_stdin, STDIN_FILENO);
                close(*saved_stdin);
                *saved_stdin = -1;
            }
            return 0;
        }
        dup2(fd, STDOUT_FILENO);
        close(fd);
    }
    
    return 1;  // Success
}

// Function to restore original I/O after built-in command execution
static void restore_redirection(int saved_stdin, int saved_stdout) {
    if (saved_stdin != -1) {
        dup2(saved_stdin, STDIN_FILENO);
        close(saved_stdin);
    }
    if (saved_stdout != -1) {
        dup2(saved_stdout, STDOUT_FILENO);
        close(saved_stdout);
    }
}

void cleanup(ParsedCommand *cmd, char *input, char **cmd_tokens, char *input_file, char *output_file) {
    if (cmd_tokens) {
        free(cmd_tokens);
    }
    if (input_file) {
        free(input_file);
    }
    if (output_file) {
        
    free(output_file);
    }
    for (size_t j = 0; j < cmd->count; j++) {
        if (cmd->tokens[j]) free(cmd->tokens[j]);
    }
    if (cmd->tokens) {
        free(cmd->tokens);}
    if (input) {
        free(input);
    }
}

void check_background_processes(void) {
    check_and_print_terminated_processes();
}

void execute_commands(ParsedCommand *cmd, char *input,int skip_save) {
    size_t cmd_start = 0;

    while (cmd_start < cmd->count) {
        size_t cmd_end = cmd_start;
        while (cmd_end < cmd->count && strcmp(cmd->tokens[cmd_end], ";") != 0 && strcmp(cmd->tokens[cmd_end], "&") != 0) {
            cmd_end++;
        }
        int is_background = (cmd_end < cmd->count && strcmp(cmd->tokens[cmd_end], "&") == 0);
        if (cmd_end == cmd_start) {
            write(STDERR_FILENO, "Invalid Syntax!\n", 16);
            cmd_start = is_background ? cmd_end + 1 : cmd_end + 1;
            continue;
        }
        ParsedCommand sub_cmd = { .tokens = NULL, .count = 0, .valid = 1 };
        sub_cmd.count = cmd_end - cmd_start;
        sub_cmd.tokens = malloc(sub_cmd.count * sizeof(char*));
        if (!sub_cmd.tokens) {
            write(STDERR_FILENO, "Command not found!\n", 19);
            cleanup(cmd, input, NULL, NULL, NULL);
            return;
        }
        for (size_t i = 0; i < sub_cmd.count; i++) {
            sub_cmd.tokens[i] = strdup(cmd->tokens[cmd_start + i]);
            if (!sub_cmd.tokens[i]) {
                write(STDERR_FILENO, "Command not found!\n", 19);
                for (size_t j = 0; j < i; j++) free(sub_cmd.tokens[j]);
                free(sub_cmd.tokens);
                cleanup(cmd, input, NULL, NULL, NULL);
                return;
            }
        }
        int pipe_count = 0;
        for (size_t i = 0; i < sub_cmd.count; i++) {
            if (strcmp(sub_cmd.tokens[i], "|") == 0) pipe_count++;
        }
        if (pipe_count == 0) {
            char *input_file = NULL;
            char *output_file = NULL;
            int output_append = 0;
            int input_error = 0;
            size_t cmd_token_count = 0;
            char **cmd_tokens = malloc((sub_cmd.count + 1) * sizeof(char*));
            if (!cmd_tokens) {
                write(STDERR_FILENO, "Command not found!\n", 19);
                cleanup(&sub_cmd, NULL, NULL, NULL, NULL);
                cmd_start = is_background ? cmd_end + 1 : cmd_end + 1;
                continue;
            }
            
            size_t i = 0;
            while (i < sub_cmd.count) {
                if (strcmp(sub_cmd.tokens[i], "<") == 0) {
                    i++;
                    if (i >= sub_cmd.count) {
                        write(STDERR_FILENO, "Invalid Syntax!\n", 16);
                        input_error = 1;
                        break;
                    }
                    if (access(sub_cmd.tokens[i], F_OK) != 0) {
                        input_error = 1;
                    }
                    if (input_file) free(input_file);
                    input_file = strdup(sub_cmd.tokens[i]);
                    if (!input_file) {
                        write(STDERR_FILENO, "Command not found!\n", 19);
                        input_error = 1;
                        break;
                    }
                    i++;
                    continue;
                }
                if (strcmp(sub_cmd.tokens[i], ">") == 0 || strcmp(sub_cmd.tokens[i], ">>") == 0) {
                    output_append = strcmp(sub_cmd.tokens[i], ">>") == 0;
                    i++;
                    if (i >= sub_cmd.count) {
                        write(STDERR_FILENO, "Invalid Syntax!\n", 16);
                        input_error = 1;
                        break;
                    }
                    if (output_file) free(output_file);
                    output_file = strdup(sub_cmd.tokens[i]);
                    if (!output_file) {
                        write(STDERR_FILENO, "Command not found!\n", 19);
                        input_error = 1;
                        break;
                    }
                    i++;
                    continue;
                }
                cmd_tokens[cmd_token_count] = sub_cmd.tokens[i];
                cmd_token_count++;
                i++;
            }
            cmd_tokens[cmd_token_count] = NULL;
            
            if (input_error) {
                write(STDERR_FILENO, "No such file or directory\n", 25);
                cleanup(&sub_cmd, NULL, cmd_tokens, input_file, output_file);
                cmd_start = is_background ? cmd_end + 1 : cmd_end + 1;
                continue;
            }
            
            if (cmd_token_count > 0) {
                int saved_stdin = -1, saved_stdout = -1;
                
                if (strcmp(cmd_tokens[0], "hop") == 0) {
                    ParsedCommand clean_cmd = { .tokens = cmd_tokens, .count = cmd_token_count, .valid = 1 };
                    
                    if (setup_redirection(input_file, output_file, output_append, &saved_stdin, &saved_stdout)) {
                        execute_hop(clean_cmd);
                    }
                    restore_redirection(saved_stdin, saved_stdout);
                    
                } else if (strcmp(cmd_tokens[0], "reveal") == 0) {
                    ParsedCommand clean_cmd = { .tokens = cmd_tokens, .count = cmd_token_count, .valid = 1 };
                    
                    if (setup_redirection(input_file, output_file, output_append, &saved_stdin, &saved_stdout)) {
                        execute_reveal(clean_cmd,NULL,NULL,0,0);
                    }
                    restore_redirection(saved_stdin, saved_stdout);
                    
                } else if (strcmp(cmd_tokens[0], "log") == 0) {
                    ParsedCommand clean_cmd = { .tokens = cmd_tokens, .count = cmd_token_count, .valid = 1 };
                    
                    if (setup_redirection(input_file, output_file, output_append, &saved_stdin, &saved_stdout)) {
                        execute_log(clean_cmd);
                    }
                    restore_redirection(saved_stdin, saved_stdout);
                    
                } else if (strcmp(cmd_tokens[0], "ping") == 0) {
                    ParsedCommand clean_cmd = { .tokens = cmd_tokens, .count = cmd_token_count, .valid = 1 };
                    
                    if (setup_redirection(input_file, output_file, output_append, &saved_stdin, &saved_stdout)) {
                        execute_ping(clean_cmd);
                    }
                    restore_redirection(saved_stdin, saved_stdout);
                    cleanup(&sub_cmd, NULL, cmd_tokens, input_file, output_file);
                    cmd_start = is_background ? cmd_end + 1 : cmd_end + 1;
                    continue;
                    
                } else if (strcmp(cmd_tokens[0], "activities") == 0) {
                    if (setup_redirection(input_file, output_file, output_append, &saved_stdin, &saved_stdout)) {
                        remove_terminated_processes();
                        print_activities();
                    }
                    restore_redirection(saved_stdin, saved_stdout);
                    cleanup(&sub_cmd, NULL, cmd_tokens, input_file, output_file);
                    cmd_start = is_background ? cmd_end + 1 : cmd_end + 1;
                    continue;
                    
                } else if (strcmp(cmd_tokens[0], "fg") == 0) {
                    ParsedCommand clean_cmd = { .tokens = cmd_tokens, .count = cmd_token_count, .valid = 1 };
                    
                    if (setup_redirection(input_file, output_file, output_append, &saved_stdin, &saved_stdout)) {
                        execute_fg(clean_cmd);
                    }
                    restore_redirection(saved_stdin, saved_stdout);
                    cleanup(&sub_cmd, NULL, cmd_tokens, input_file, output_file);
                    cmd_start = is_background ? cmd_end + 1 : cmd_end + 1;
                    continue;
                    
                } else if (strcmp(cmd_tokens[0], "bg") == 0) {
                    ParsedCommand clean_cmd = { .tokens = cmd_tokens, .count = cmd_token_count, .valid = 1 };
                    
                    if (setup_redirection(input_file, output_file, output_append, &saved_stdin, &saved_stdout)) {
                        execute_bg(clean_cmd);
                    }
                    restore_redirection(saved_stdin, saved_stdout);
                    cleanup(&sub_cmd, NULL, cmd_tokens, input_file, output_file);
                    cmd_start = is_background ? cmd_end + 1 : cmd_end + 1;
                    continue;
                    
                } 
                else {
                    pid_t pid = fork();
                    if (pid == -1) {
                        write(STDERR_FILENO, "Fork failed\n", 12);
                    } else if (pid == 0) {
                        // Child process
                        // Reset signal handlers to default in child
                        signal(SIGINT, SIG_DFL);
                        signal(SIGTSTP, SIG_DFL);
                        
                        // Create new process group for the child
                        setpgid(0, 0);
                        
                        if (is_background) {
                            int fd = open("/dev/null", O_RDONLY);
                            if (fd != -1) {
                                dup2(fd, STDIN_FILENO);
                                close(fd);
                            }
                        } else {
                            // For foreground processes, give terminal control to the child
                            if (isatty(STDIN_FILENO)) {
                                tcsetpgrp(STDIN_FILENO, getpid());
                            }
                        }
                        
                        execute_external(cmd_tokens, cmd_token_count, input_file, output_file, output_append, is_background);
                    } else {
                        // Parent process
                        // Set child's process group
                        setpgid(pid, pid);
                        
                        if (is_background) {
                            // Add to activities tracking with job number
                            // Use the full command for better tracking (join all args)
                            char full_cmd[256] = "";
                            for (size_t i = 0; i < cmd_token_count && i < 10; i++) {
                                if (i > 0) strcat(full_cmd, " ");
                                strncat(full_cmd, cmd_tokens[i], sizeof(full_cmd) - strlen(full_cmd) - 1);
                            }
                            add_job_with_number(pid, full_cmd[0] ? full_cmd : cmd_tokens[0], next_job_number, 0); // 0 = running
                            
                            char buffer[64];
                            int len = snprintf(buffer, sizeof(buffer), "[%d] %d\n", next_job_number, pid);
                            write(STDOUT_FILENO, buffer, len);
                            next_job_number++;
                        } else {
                            // For foreground processes
                            // Set up signal handling for foreground process
                            set_foreground_pgid(pid);
                            set_foreground_command(cmd_tokens[0]);
                            
                            // Give terminal control to child process group
                            if (isatty(STDIN_FILENO)) {
                                tcsetpgrp(STDIN_FILENO, pid);
                            }
                            
                            // Wait for child - handle signals properly
                            int status;
                            pid_t wait_result;
                            
                            while (1) {
                                wait_result = waitpid(pid, &status, WUNTRACED);
                                if (wait_result == pid) {
                                    // Child status changed
                                    break;
                                } else if (wait_result == -1) {
                                    if (errno == EINTR) {
                                        // Interrupted by signal, continue waiting
                                        continue;
                                    } else {
                                        // Real error
                                        break;
                                    }
                                }
                            }
                            
                            // Take back terminal control first
                            if (isatty(STDIN_FILENO)) {
                                tcsetpgrp(STDIN_FILENO, getpgrp());
                            }
                            // Check what happened to the process
                            if (wait_result == pid && WIFSTOPPED(status)) {
                                add_job_with_number(pid, cmd_tokens[0], next_job_number, 1); 
                                
                                char msgbuf[128];
                                int len = snprintf(msgbuf, sizeof(msgbuf), "\n[%d] Stopped %s\n",
                                                next_job_number, cmd_tokens[0]);
                                write(STDOUT_FILENO, msgbuf, len);
                                fsync(STDOUT_FILENO);  
                                next_job_number++;
                                
                                if (isatty(STDIN_FILENO)) {
                                    tcsetpgrp(STDIN_FILENO, getpgrp());
                                }
                            } else {
                                remove_process(pid);
                            }
                            
                            // Clear foreground info
                            set_foreground_pgid(0);
                            set_foreground_command(NULL);
                        }
                    }
                }
          
          
            } else {
                write(STDERR_FILENO, "Command not found!\n", 19);
            }
            cleanup(&sub_cmd, NULL, cmd_tokens, input_file, output_file);
        } else {

            pid_t pid = fork();
            if (pid == -1) {
                write(STDERR_FILENO, "Fork failed\n", 12);
            } 
            else if (pid == 0) {
                // Child process
                // Reset signal handlers to default in child
                signal(SIGINT, SIG_DFL);
                signal(SIGTSTP, SIG_DFL);
                
                setpgid(0, 0);
                
                if (is_background) {
                    int fd = open("/dev/null", O_RDONLY);
                    if (fd != -1) {
                        dup2(fd, STDIN_FILENO);
                        close(fd);
                    }
                } else {
                    if (isatty(STDIN_FILENO)) {
                        tcsetpgrp(STDIN_FILENO, getpid());
                    }
                }
                
                execute_pipeline(&sub_cmd, NULL, pipe_count);
                _exit(1);
            } 
             else {
                // Parent process
                setpgid(pid, pid);
                
                if (is_background) {
                    // Add to activities tracking for pipelines with job number
                    add_job_with_number(pid, sub_cmd.tokens[0], next_job_number, 0); // 0 = running
                    
                    char buffer[64];
                    int len = snprintf(buffer, sizeof(buffer), "[%d] %d\n", next_job_number, pid);
                    write(STDOUT_FILENO, buffer, len);
                    next_job_number++;
                } else {
                    // For foreground pipelines
                    set_foreground_pgid(pid);
                    set_foreground_command(sub_cmd.tokens[0]);
                    
                    if (isatty(STDIN_FILENO)) {
                        tcsetpgrp(STDIN_FILENO, pid);
                    }
                    
                    int status;
                    pid_t wait_result;
                    
                    while (1) {
                        wait_result = waitpid(pid, &status, WUNTRACED);
                        if (wait_result == pid) {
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
                    
                    if (wait_result == pid && WIFSTOPPED(status)) {
                        // Process was stopped (Ctrl-Z) - add to job list and print message
                        add_job_with_number(pid, sub_cmd.tokens[0], next_job_number, 1); // 1 = stopped
                        
                        // Print stopped message
                        char msgbuf[128];
                        int len = snprintf(msgbuf, sizeof(msgbuf), "\n[%d] Stopped %s\n",
                                        next_job_number, sub_cmd.tokens[0]);
                        write(STDOUT_FILENO, msgbuf, len);
                        fsync(STDOUT_FILENO);  // Ensure output is flushed
                        next_job_number++;
                        
                        // Ensure terminal control is taken back
                        if (isatty(STDIN_FILENO)) {
                            tcsetpgrp(STDIN_FILENO, getpgrp());
                        }
                    } else {
                        // Process terminated
                        remove_process(pid);
                    }
                    
                    // Clear foreground info
                    set_foreground_pgid(0);
                    set_foreground_command(NULL);
                }
            }
            cleanup(&sub_cmd, NULL, NULL, NULL, NULL);
        }
        cmd_start = is_background ? cmd_end + 1 : cmd_end + 1;
    }
    cleanup(cmd, input, NULL, NULL, NULL);
}