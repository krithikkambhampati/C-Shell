#include "../include/shell.h"
#include <unistd.h>
#include <sys/wait.h>
#include <string.h>
#include <fcntl.h>
#include <errno.h>
#include "../include/activities.h"

void execute_external(char **tokens, size_t count, char *input_file, char *output_file, int output_append, int is_background) {
    
    if (input_file) {
        int fd = open(input_file, O_RDONLY);
        if (fd == -1) {
            write(STDERR_FILENO, "No such file or directory\n", 26);
            _exit(1);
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
            _exit(1);
        }
        dup2(fd, STDOUT_FILENO);
        close(fd);
    }
    execvp(tokens[0], tokens);
    write(STDERR_FILENO, "Command not found!\n", 19);
    _exit(1);
}