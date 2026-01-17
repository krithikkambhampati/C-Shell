#include "../include/shell.h"
#include "../include/prompt.h"
#include "../include/input.h"
#include "../include/parser.h"
#include "../include/command.h"
#include "../include/log.h"
#include "../include/signals.h"
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <pwd.h>
#include <errno.h>
#include <signal.h>

char home_dir[MAX_PATH];
char prev_dir[MAX_PATH];
char current_dir[MAX_PATH];

void initialize_shell(void) {
    if (getcwd(home_dir, MAX_PATH) == NULL) {
        write(STDERR_FILENO, "Error: Could not get home directory\n", 35);
        exit(1);
    }
    prev_dir[0] = '\0';
    if (getcwd(current_dir, MAX_PATH) == NULL) {
        write(STDERR_FILENO, "Error: Could not get initial directory\n", 38);
        exit(1);
    }
    
    setup_signal_handlers();
}

void run_shell_loop(void) {
    while (1) {
        check_background_processes();
        display_prompt();
        char *input = read_input();
        //  if input was interrupted by a signal
        if (input == NULL && errno == EINTR) {
            // Signal interrupted the read, check which signal
            int signal_type = process_pending_signals();
            if (signal_type == 1) {
                // SIGINT received at empty prompt - continue to next iteration
                continue;
            } else if (signal_type == 2) {
                // SIGTSTP received - continue to next iteration  
                continue;
            }
            continue;
        }
        
        if (handle_eof(input)) {
            return;
        }
        if (!input || strcmp(input, "\0") == 0) {
            if (input) free(input);
            continue;
        }
        
        ParsedCommand cmd = parse_shell_cmd(input);
        int skip_save = 0;
        
        if (cmd.valid && cmd.count > 0) {
            for (size_t i = 0; i < cmd.count; i++) {
                if (strcmp(cmd.tokens[i], "log") == 0) {
                    skip_save = 1;
                    break;
                }
            }
        }
        
        if (!skip_save) {
            save_command(input);
        }
        
        if (!cmd.valid || cmd.count == 0) {
            write(STDERR_FILENO, "Invalid Syntax!\n", 16);
            for (size_t j = 0; j < cmd.count; j++) {
                if (cmd.tokens[j]) free(cmd.tokens[j]);
            }
            if (cmd.tokens) free(cmd.tokens);
            if (input) free(input);
            continue;
        }
        
        execute_commands(&cmd, input, skip_save);
    }
}

int main(void) {
    initialize_shell();
    run_shell_loop();
    return 0;
}