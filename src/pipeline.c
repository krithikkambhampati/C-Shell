#include "../include/pipeline.h"
#include "../include/hop.h"
#include "../include/reveal.h"
#include "../include/log.h"
#include "../include/ping.h"
#include "../include/activities.h"
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/wait.h>

void execute_pipeline(ParsedCommand *cmd, char *input, int pipe_count)
{
    int pipes[pipe_count][2];
    pid_t pids[pipe_count + 1];
    size_t cmd_start = 0;
    for (int i = 0; i <= pipe_count; i++)
    {
        char *input_file = NULL;
        char *output_file = NULL;
        int output_append = 0;
        int input_error = 0;
        size_t cmd_token_count = 0;
        char **cmd_tokens = malloc(cmd->count * sizeof(char *));
        if (!cmd_tokens)
        {
            write(STDERR_FILENO, "Command not found!\n", 19);
            for (size_t j = 0; j < cmd->count; j++)
            {
                if (cmd->tokens[j])
                    free(cmd->tokens[j]);
            }
            if (cmd->tokens)
                free(cmd->tokens);
            if (input)
                free(input);
            return;
        }
        size_t j = cmd_start;
        while (j < cmd->count && strcmp(cmd->tokens[j], "|") != 0 && strcmp(cmd->tokens[j], ";") != 0 && strcmp(cmd->tokens[j], "&") != 0)
        {
            if (strcmp(cmd->tokens[j], "<") == 0)
            {
                j++;
                if (j >= cmd->count || strcmp(cmd->tokens[j], "|") == 0)
                {
                    write(STDERR_FILENO, "Invalid Syntax!\n", 16);
                    input_error = 1;
                    break;
                }
                if (access(cmd->tokens[j], F_OK) != 0)
                {
                    input_error = 1;
                }
                if (input_file)
                    free(input_file);
                input_file = strdup(cmd->tokens[j]);
                if (!input_file)
                {
                    write(STDERR_FILENO, "Command not found!\n", 19);
                    input_error = 1;
                    break;
                }
                j++;
                continue;
            }
            if (strcmp(cmd->tokens[j], ">") == 0 || strcmp(cmd->tokens[j], ">>") == 0)
            {
                output_append = strcmp(cmd->tokens[j], ">>") == 0;
                j++;
                if (j >= cmd->count || strcmp(cmd->tokens[j], "|") == 0)
                {
                    write(STDERR_FILENO, "Invalid Syntax!\n", 16);
                    input_error = 1;
                    break;
                }
                if (output_file)
                    free(output_file);
                output_file = strdup(cmd->tokens[j]);
                if (!output_file)
                {
                    write(STDERR_FILENO, "Command not found!\n", 19);
                    input_error = 1;
                    break;
                }
                j++;
                continue;
            }
            cmd_tokens[cmd_token_count] = cmd->tokens[j];
            cmd_token_count++;
            j++;
        }
        if (input_error || cmd_token_count == 0)
        {
            if (input_error)
                write(STDERR_FILENO, "No such file or directory\n", 25);
            else
                write(STDERR_FILENO, "Command not found!\n", 19);
            free(cmd_tokens);
            if (input_file)
                free(input_file);
            if (output_file)
                free(output_file);
            for (size_t j = 0; j < cmd->count; j++)
            {
                if (cmd->tokens[j])
                    free(cmd->tokens[j]);
            }
            if (cmd->tokens)
                free(cmd->tokens);
            if (input)
                free(input);
            return;
        }
        if (i < pipe_count)
        {
            if (pipe(pipes[i]) == -1)
            {
                write(STDERR_FILENO, "Pipe failed\n", 12);
                free(cmd_tokens);
                if (input_file)
                    free(input_file);
                if (output_file)
                    free(output_file);
                for (size_t j = 0; j < cmd->count; j++)
                {
                    if (cmd->tokens[j])
                        free(cmd->tokens[j]);
                }
                if (cmd->tokens)
                    free(cmd->tokens);
                if (input)
                    free(input);
                return;
            }
        }
        pids[i] = fork();
        if (pids[i] == -1)
        {
            write(STDERR_FILENO, "Fork failed\n", 12);
            free(cmd_tokens);
            if (input_file)
                free(input_file);
            if (output_file)
                free(output_file);
            for (size_t j = 0; j < cmd->count; j++)
            {
                if (cmd->tokens[j])
                    free(cmd->tokens[j]);
            }
            if (cmd->tokens)
                free(cmd->tokens);
            if (input)
                free(input);
            return;
        }
        if (pids[i] == 0)
        {
            // Child process - set up pipes
            if (i > 0)
            {
                dup2(pipes[i - 1][0], STDIN_FILENO);
                close(pipes[i - 1][0]);
                close(pipes[i - 1][1]);
            }
            if (i < pipe_count)
            {
                dup2(pipes[i][1], STDOUT_FILENO);
                close(pipes[i][0]);
                close(pipes[i][1]);
            }
            for (int k = 0; k < pipe_count; k++)
            {
                if (k != i && k != i - 1)
                {
                    close(pipes[k][0]);
                    close(pipes[k][1]);
                }
            }

            // Handle redirection for this command
            if (input_file)
            {
                int fd = open(input_file, O_RDONLY);
                if (fd == -1)
                {
                    write(STDERR_FILENO, "No such file or directory\n", 26);
                    _exit(1);
                }
                dup2(fd, STDIN_FILENO);
                close(fd);
            }
            if (output_file)
            {
                int flags = O_WRONLY | O_CREAT | (output_append ? O_APPEND : O_TRUNC);
                int fd = open(output_file, flags, 0644);
                if (fd == -1)
                {
                    write(STDERR_FILENO, "No such file or directory\n", 26);
                    _exit(1);
                }
                dup2(fd, STDOUT_FILENO);
                close(fd);
            }

            cmd_tokens[cmd_token_count] = NULL;

            if (strcmp(cmd_tokens[0], "hop") == 0)
            {
                ParsedCommand clean_cmd = {.tokens = cmd_tokens, .count = cmd_token_count, .valid = 1};
                execute_hop(clean_cmd);
                _exit(0);
            }
            else if (strcmp(cmd_tokens[0], "reveal") == 0)
            {
                ParsedCommand clean_cmd = {.tokens = cmd_tokens, .count = cmd_token_count, .valid = 1};
                execute_reveal(clean_cmd, NULL, NULL, 0, 0);
                _exit(0);
            }
            else if (strcmp(cmd_tokens[0], "log") == 0)
            {
                ParsedCommand clean_cmd = {.tokens = cmd_tokens, .count = cmd_token_count, .valid = 1};
                execute_log(clean_cmd);
                _exit(0);
            }
            else if (strcmp(cmd_tokens[0], "ping") == 0)
            {
                ParsedCommand clean_cmd = {.tokens = cmd_tokens, .count = cmd_token_count, .valid = 1};
                execute_ping(clean_cmd);
                _exit(0);
            }
            else if (strcmp(cmd_tokens[0], "activities") == 0)
            {
                remove_terminated_processes();
                print_activities();
                _exit(0); // Exit successfully after activities
            }
            else
            {
                // External command
                execvp(cmd_tokens[0], cmd_tokens);
                write(STDERR_FILENO, "Command not found!\n", 19);
                _exit(1);
            }
        }
        free(cmd_tokens);
        if (input_file)
            free(input_file);
        if (output_file)
            free(output_file);
        cmd_start = j + 1;
    }
    for (int i = 0; i < pipe_count; i++)
    {
        close(pipes[i][0]);
        close(pipes[i][1]);
    }
    for (int i = 0; i <= pipe_count; i++)
    {
        waitpid(pids[i], NULL, 0);
    }
    for (size_t j = 0; j < cmd->count; j++)
    {
        if (cmd->tokens[j])
            free(cmd->tokens[j]);
    }
    if (cmd->tokens)
        free(cmd->tokens);
    if (input)
        free(input);
}