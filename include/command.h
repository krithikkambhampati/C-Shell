#ifndef COMMAND_H
#define COMMAND_H

#include "parser.h"
#include <sys/types.h>

typedef struct {
    pid_t pid;
    char *command_name;
    int job_number;
} BackgroundProcess;

void cleanup(ParsedCommand *cmd, char *input, char **cmd_tokens, char *input_file, char *output_file);
void check_background_processes(void);
void execute_commands(ParsedCommand *cmd, char *input,int skip_save);
void execute_external(char **tokens, size_t count, char *input_file, char *output_file, int output_append, int is_background);

#endif