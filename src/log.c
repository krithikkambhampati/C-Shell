#include "../include/log.h"
#include "../include/shell.h"
#include "../include/parser.h"
#include "../include/hop.h"
#include "../include/reveal.h"
#include "../include/execute.h"
#include "../include/fg_bg.h"
#include <unistd.h>
#include <fcntl.h>
#include <string.h>
#include <stdlib.h>
#include <sys/wait.h>

#define HISTORY_FILE ".shell_history"
#define MAX_HISTORY 15
#define MAX_LINE 4096

static void get_history_path(char *path) {
    strncpy(path, home_dir, MAX_PATH - 1);
    path[MAX_PATH - 1] = '\0';
    strcat(path, "/src/");
    strcat(path, HISTORY_FILE);
}

static int read_history(char lines[MAX_HISTORY][MAX_LINE], char **last_cmd) {
    char history_path[MAX_PATH];
    get_history_path(history_path);
    int count = 0;
    int fd = open(history_path, O_RDONLY);
    if (fd >= 0) {
        char buffer[MAX_LINE];
        int pos = 0;
        while (count < MAX_HISTORY) {
            ssize_t bytes = read(fd, &buffer[pos], 1);
            if (bytes <= 0) break;
            if (buffer[pos] == '\n' || pos == MAX_LINE - 1) {
                buffer[pos] = '\0';
                strncpy(lines[count], buffer, MAX_LINE - 1);
                lines[count][MAX_LINE - 1] = '\0';
                count++;
                pos = 0;
            } else {
                pos++;
            }
        }
        close(fd);
    }
    if (count > 0) {
        *last_cmd = lines[count - 1];
    }
    return count;
}

static void write_history(char lines[MAX_HISTORY][MAX_LINE], int count) {
    char history_path[MAX_PATH];
    get_history_path(history_path);
    int fd = open(history_path, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd >= 0) {
        for (int i = 0; i < count; i++) {
            write(fd, lines[i], strlen(lines[i]));
            write(fd, "\n", 1);
        }
        close(fd);
    }
}

void save_command(const char *command) {
    char lines[MAX_HISTORY][MAX_LINE];
    char *last_cmd = NULL;
    int count = read_history(lines, &last_cmd);
    if (last_cmd && strcmp(last_cmd, command) == 0) {
        return;
    }
    if (count >= MAX_HISTORY) {
        for (int i = 1; i < MAX_HISTORY; i++) {
            strncpy(lines[i - 1], lines[i], MAX_LINE - 1);
            lines[i - 1][MAX_LINE - 1] = '\0';
        }
        count--;
    }
    strncpy(lines[count], command, MAX_LINE - 1);
    lines[count][MAX_LINE - 1] = '\0';
    count++;
    write_history(lines, count);
}

void execute_log(ParsedCommand cmd) {
    char history_path[MAX_PATH];
    get_history_path(history_path);
    if (cmd.count == 1) {
        char lines[MAX_HISTORY][MAX_LINE];
        char *last_cmd = NULL;
        int count = read_history(lines, &last_cmd);
        for (int i = 0; i < count; i++) {
            write(STDOUT_FILENO, lines[i], strlen(lines[i]));
            write(STDOUT_FILENO, "\n", 1);
        }
    } else if (cmd.count == 2 && strcmp(cmd.tokens[1], "purge") == 0) {
        int fd = open(history_path, O_WRONLY | O_CREAT | O_TRUNC, 0644);
        if (fd >= 0) close(fd);
    } else if (cmd.count == 3 && strcmp(cmd.tokens[1], "execute") == 0) {
        int index = atoi(cmd.tokens[2]);
        if (index < 1 || index > MAX_HISTORY) {
            write(STDERR_FILENO, "Invalid index\n", 14);
            return;
        }
        char lines[MAX_HISTORY][MAX_LINE];
        char *last_cmd = NULL;
        int count = read_history(lines, &last_cmd);
        if (index > count) {
            write(STDERR_FILENO, "Invalid index\n", 14);
            return;
        }
        char *exec_cmd = lines[count - index];
        ParsedCommand new_cmd = parse_shell_cmd(exec_cmd);
        if (!new_cmd.valid || new_cmd.count == 0) {
            write(STDERR_FILENO, "Invalid Syntax!\n", 16);
            goto cleanup;
        }
        
        // Parse the command and separate redirection
        char *new_input_file = NULL;
        char *new_output_file = NULL;
        int new_output_append = 0;
        int input_error = 0;
        size_t new_cmd_token_count = 0;
        char **new_cmd_tokens = malloc((new_cmd.count + 1) * sizeof(char*));
        if (!new_cmd_tokens) {
            write(STDERR_FILENO, "Command not found!\n", 19);
            goto cleanup;
        }
        
        size_t i = 0;
        while (i < new_cmd.count && strcmp(new_cmd.tokens[i], ";") != 0 && strcmp(new_cmd.tokens[i], "&") != 0) {
            if (strcmp(new_cmd.tokens[i], "<") == 0) {
                i++;
                if (i >= new_cmd.count) {
                    input_error = 1;
                    break;
                }
                if (access(new_cmd.tokens[i], F_OK) != 0) {
                    input_error = 1;
                }
                if (new_input_file) free(new_input_file);
                new_input_file = strdup(new_cmd.tokens[i]);
                i++;
            } else if (strcmp(new_cmd.tokens[i], ">") == 0 || strcmp(new_cmd.tokens[i], ">>") == 0) {
                new_output_append = strcmp(new_cmd.tokens[i], ">>") == 0;
                i++;
                if (i >= new_cmd.count) {
                    input_error = 1;
                    break;
                }
                if (new_output_file) free(new_output_file);
                new_output_file = strdup(new_cmd.tokens[i]);
                i++;
            } else {
                // Only include command parts, not redirection
                new_cmd_tokens[new_cmd_token_count] = new_cmd.tokens[i];
                new_cmd_token_count++;
                i++;
            }
        }
        new_cmd_tokens[new_cmd_token_count] = NULL;
        
        if (input_error) {
            write(STDERR_FILENO, "No such file or directory\n", 25);
        } else if (new_cmd_token_count > 0) {
            // Handle built-in commands directly with proper redirection
            if (strcmp(new_cmd_tokens[0], "hop") == 0) {
                // Set up redirection
                int saved_stdin = -1, saved_stdout = -1;
                int redirect_ok = 1;
                
                if (new_input_file) {
                    int fd = open(new_input_file, O_RDONLY);
                    if (fd == -1) {
                        write(STDERR_FILENO, "No such file or directory\n", 26);
                        redirect_ok = 0;
                    } else {
                        saved_stdin = dup(STDIN_FILENO);
                        dup2(fd, STDIN_FILENO);
                        close(fd);
                    }
                }
                if (redirect_ok && new_output_file) {
                    int flags = O_WRONLY | O_CREAT | (new_output_append ? O_APPEND : O_TRUNC);
                    int fd = open(new_output_file, flags, 0644);
                    if (fd == -1) {
                        write(STDERR_FILENO, "No such file or directory\n", 26);
                        redirect_ok = 0;
                    } else {
                        saved_stdout = dup(STDOUT_FILENO);
                        dup2(fd, STDOUT_FILENO);
                        close(fd);
                    }
                }
                
                if (redirect_ok) {
                    // Create clean command with only command parts
                    ParsedCommand clean_cmd = { .tokens = new_cmd_tokens, .count = new_cmd_token_count, .valid = 1 };
                    execute_hop(clean_cmd);
                }
                
                // Restore redirection
                if (saved_stdin != -1) {
                    dup2(saved_stdin, STDIN_FILENO);
                    close(saved_stdin);
                }
                if (saved_stdout != -1) {
                    dup2(saved_stdout, STDOUT_FILENO);
                    close(saved_stdout);
                }
            } else if (strcmp(new_cmd_tokens[0], "reveal") == 0) {
                // Set up redirection
                int saved_stdin = -1, saved_stdout = -1;
                int redirect_ok = 1;
                
                if (new_input_file) {
                    int fd = open(new_input_file, O_RDONLY);
                    if (fd == -1) {
                        write(STDERR_FILENO, "No such file or directory\n", 26);
                        redirect_ok = 0;
                    } else {
                        saved_stdin = dup(STDIN_FILENO);
                        dup2(fd, STDIN_FILENO);
                        close(fd);
                    }
                }
                if (redirect_ok && new_output_file) {
                    int flags = O_WRONLY | O_CREAT | (new_output_append ? O_APPEND : O_TRUNC);
                    int fd = open(new_output_file, flags, 0644);
                    if (fd == -1) {
                        write(STDERR_FILENO, "No such file or directory\n", 26);
                        redirect_ok = 0;
                    } else {
                        saved_stdout = dup(STDOUT_FILENO);
                        dup2(fd, STDOUT_FILENO);
                        close(fd);
                    }
                }
                
                if (redirect_ok) {
                    // Create clean command with only command parts
                    ParsedCommand clean_cmd = { .tokens = new_cmd_tokens, .count = new_cmd_token_count, .valid = 1 };
                    execute_reveal(clean_cmd,NULL,NULL,0,0);
                }
                
                // Restore redirection
                if (saved_stdin != -1) {
                    dup2(saved_stdin, STDIN_FILENO);
                    close(saved_stdin);
                }
                if (saved_stdout != -1) {
                    dup2(saved_stdout, STDOUT_FILENO);
                    close(saved_stdout);
                }
            } else if (strcmp(new_cmd_tokens[0], "activities") == 0) {
                // Set up redirection
                int saved_stdin = -1, saved_stdout = -1;
                int redirect_ok = 1;
                
                if (new_input_file) {
                    int fd = open(new_input_file, O_RDONLY);
                    if (fd == -1) {
                        write(STDERR_FILENO, "No such file or directory\n", 26);
                        redirect_ok = 0;
                    } else {
                        saved_stdin = dup(STDIN_FILENO);
                        dup2(fd, STDIN_FILENO);
                        close(fd);
                    }
                }
                if (redirect_ok && new_output_file) {
                    int flags = O_WRONLY | O_CREAT | (new_output_append ? O_APPEND : O_TRUNC);
                    int fd = open(new_output_file, flags, 0644);
                    if (fd == -1) {
                        write(STDERR_FILENO, "No such file or directory\n", 26);
                        redirect_ok = 0;
                    } else {
                        saved_stdout = dup(STDOUT_FILENO);
                        dup2(fd, STDOUT_FILENO);
                        close(fd);
                    }
                }
                
                if (redirect_ok) {
                    remove_terminated_processes();
                    print_activities();
                }
                
                // Restore redirection
                if (saved_stdin != -1) {
                    dup2(saved_stdin, STDIN_FILENO);
                    close(saved_stdin);
                }
                if (saved_stdout != -1) {
                    dup2(saved_stdout, STDOUT_FILENO);
                    close(saved_stdout);
                }
            } else if (strcmp(new_cmd_tokens[0], "ping") == 0) {
                // Set up redirection
                int saved_stdin = -1, saved_stdout = -1;
                int redirect_ok = 1;
                
                if (new_input_file) {
                    int fd = open(new_input_file, O_RDONLY);
                    if (fd == -1) {
                        write(STDERR_FILENO, "No such file or directory\n", 26);
                        redirect_ok = 0;
                    } else {
                        saved_stdin = dup(STDIN_FILENO);
                        dup2(fd, STDIN_FILENO);
                        close(fd);
                    }
                }
                if (redirect_ok && new_output_file) {
                    int flags = O_WRONLY | O_CREAT | (new_output_append ? O_APPEND : O_TRUNC);
                    int fd = open(new_output_file, flags, 0644);
                    if (fd == -1) {
                        write(STDERR_FILENO, "No such file or directory\n", 26);
                        redirect_ok = 0;
                    } else {
                        saved_stdout = dup(STDOUT_FILENO);
                        dup2(fd, STDOUT_FILENO);
                        close(fd);
                    }
                }
                
                if (redirect_ok) {
                    ParsedCommand clean_cmd = { .tokens = new_cmd_tokens, .count = new_cmd_token_count, .valid = 1 };
                    execute_ping(clean_cmd);
                }
                
                // Restore redirection
                if (saved_stdin != -1) {
                    dup2(saved_stdin, STDIN_FILENO);
                    close(saved_stdin);
                }
                if (saved_stdout != -1) {
                    dup2(saved_stdout, STDOUT_FILENO);
                    close(saved_stdout);
                }
            } else if (strcmp(new_cmd_tokens[0], "fg") == 0) {
                // Set up redirection
                int saved_stdin = -1, saved_stdout = -1;
                int redirect_ok = 1;
                
                if (new_input_file) {
                    int fd = open(new_input_file, O_RDONLY);
                    if (fd == -1) {
                        write(STDERR_FILENO, "No such file or directory\n", 26);
                        redirect_ok = 0;
                    } else {
                        saved_stdin = dup(STDIN_FILENO);
                        dup2(fd, STDIN_FILENO);
                        close(fd);
                    }
                }
                if (redirect_ok && new_output_file) {
                    int flags = O_WRONLY | O_CREAT | (new_output_append ? O_APPEND : O_TRUNC);
                    int fd = open(new_output_file, flags, 0644);
                    if (fd == -1) {
                        write(STDERR_FILENO, "No such file or directory\n", 26);
                        redirect_ok = 0;
                    } else {
                        saved_stdout = dup(STDOUT_FILENO);
                        dup2(fd, STDOUT_FILENO);
                        close(fd);
                    }
                }
                
                if (redirect_ok) {
                    ParsedCommand clean_cmd = { .tokens = new_cmd_tokens, .count = new_cmd_token_count, .valid = 1 };
                    execute_fg(clean_cmd);
                }
                
                // Restore redirection
                if (saved_stdin != -1) {
                    dup2(saved_stdin, STDIN_FILENO);
                    close(saved_stdin);
                }
                if (saved_stdout != -1) {
                    dup2(saved_stdout, STDOUT_FILENO);
                    close(saved_stdout);
                }
            } else if (strcmp(new_cmd_tokens[0], "bg") == 0) {
                // Set up redirection
                int saved_stdin = -1, saved_stdout = -1;
                int redirect_ok = 1;
                
                if (new_input_file) {
                    int fd = open(new_input_file, O_RDONLY);
                    if (fd == -1) {
                        write(STDERR_FILENO, "No such file or directory\n", 26);
                        redirect_ok = 0;
                    } else {
                        saved_stdin = dup(STDIN_FILENO);
                        dup2(fd, STDIN_FILENO);
                        close(fd);
                    }
                }
                if (redirect_ok && new_output_file) {
                    int flags = O_WRONLY | O_CREAT | (new_output_append ? O_APPEND : O_TRUNC);
                    int fd = open(new_output_file, flags, 0644);
                    if (fd == -1) {
                        write(STDERR_FILENO, "No such file or directory\n", 26);
                        redirect_ok = 0;
                    } else {
                        saved_stdout = dup(STDOUT_FILENO);
                        dup2(fd, STDOUT_FILENO);
                        close(fd);
                    }
                }
                
                if (redirect_ok) {
                    ParsedCommand clean_cmd = { .tokens = new_cmd_tokens, .count = new_cmd_token_count, .valid = 1 };
                    execute_bg(clean_cmd);
                }
                
                // Restore redirection
                if (saved_stdin != -1) {
                    dup2(saved_stdin, STDIN_FILENO);
                    close(saved_stdin);
                }
                if (saved_stdout != -1) {
                    dup2(saved_stdout, STDOUT_FILENO);
                    close(saved_stdout);
                }
            } else {
                // External command - fork and execute
                pid_t pid = fork();
                if (pid == 0) {
                    execute_external(new_cmd_tokens, new_cmd_token_count, new_input_file, new_output_file, new_output_append, 0);
                } else if (pid > 0) {
                    int status;
                    waitpid(pid, &status, 0);
                } else {
                    write(STDERR_FILENO, "Fork failed\n", 12);
                }
            }
        } 
        else {
            write(STDERR_FILENO, "Command not found!\n", 19);
        }
        if (new_cmd_tokens) free(new_cmd_tokens);
        if (new_input_file) free(new_input_file);
        if (new_output_file) free(new_output_file);
cleanup:
        for (size_t j = 0; j < new_cmd.count; j++) {
            if (new_cmd.tokens[j]) free(new_cmd.tokens[j]);
        }
        if (new_cmd.tokens) free(new_cmd.tokens);
    } else {
        write(STDERR_FILENO, "Invalid Syntax!\n", 16);
    }
}