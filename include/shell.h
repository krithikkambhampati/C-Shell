#ifndef SHELL_H
#define SHELL_H

#include <unistd.h> 
#include <pwd.h>   
#include <stdio.h> 
#include <string.h> 
#include <stdlib.h>
#include "parser.h"
#include "ping.h"
#include <signal.h>
#define MAX_PATH 1024
#define MAX_INPUT 1024


extern char home_dir[MAX_PATH];
extern char prev_dir[MAX_PATH];
extern char current_dir[MAX_PATH];

void initialize_shell(void);
void run_shell_loop(void);
void display_directory(void);

char* read_input(void);


int execute_hop(ParsedCommand cmd);
void execute_reveal(ParsedCommand cmd,char *input_file, char *output_file, int output_append,int is_background);
void execute_external(char **tokens, size_t count, char *input_file, char *output_file, int output_append,int is_background);
void execute_log(ParsedCommand cmd);
void check_background_processes(void);


int check_signals(void);

int process_pending_signals(void);
extern volatile sig_atomic_t need_prompt_redisplay;
#include "pipeline.h"
#include "command.h"
#include "activities.h"

#endif 