#define _GNU_SOURCE
#include "../include/reveal.h"
#include "../include/shell.h"
#include "hop.h"
#include <dirent.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <stdio.h>
#include <fcntl.h>
#include <ctype.h>
#include <strings.h>

static int compare_entries(const void* a, const void* b) {
    const char* name_a = *(const char**)a;
    const char* name_b = *(const char**)b;
    return strcmp(name_a, name_b);
}

void execute_reveal(ParsedCommand cmd, char *input_file, char *output_file, int output_append, int is_background) {
    
    int show_hidden = 0;
    int line_format = 0;
    char *dir_arg = NULL;
    
    for (size_t i = 1; i < cmd.count; i++) {
        if (cmd.tokens[i][0] == '-') {
            if(strcmp(cmd.tokens[i],"-")==0){
                 dir_arg = cmd.tokens[i];
            } else {
                for (size_t j = 1; cmd.tokens[i][j] != '\0'; j++) {
                    if (cmd.tokens[i][j] == 'a') {
                        show_hidden = 1;
                    } 
                    else if (cmd.tokens[i][j] == 'l') {
                        line_format = 1;
                    } else {
                        write(STDOUT_FILENO, "reveal: Invalid Syntax!\n", 24);
                        return;
                    }
                }
            }
        } else if (dir_arg == NULL) {
            dir_arg = cmd.tokens[i];
        } else {
            write(STDOUT_FILENO, "reveal: Invalid Syntax!\n", 24);
            return;
        }
    }
    
    char saved_cwd[MAX_PATH];
    char saved_prev_dir[MAX_PATH];
    strncpy(saved_cwd, current_dir, MAX_PATH - 1);
    saved_cwd[MAX_PATH - 1] = '\0';
    strncpy(saved_prev_dir, prev_dir, MAX_PATH - 1);
    saved_prev_dir[MAX_PATH - 1] = '\0';

    char target_dir[MAX_PATH];
    int hop_worked = 0;
    if (dir_arg != NULL) {
        if (strcmp(dir_arg, "~") == 0) {
            if (home_dir[0] == '\0') {
                write(STDOUT_FILENO, "No such directory!\n", 19);
                return;
            }
            strncpy(target_dir, home_dir, MAX_PATH - 1);
            target_dir[MAX_PATH - 1] = '\0';
            hop_worked = 1;
        } else if (strcmp(dir_arg, "-") == 0) {
            if (prev_dir[0] == '\0') {
                write(STDOUT_FILENO, "No such directory!\n", 19);
                return;
            }
            strncpy(target_dir, prev_dir, MAX_PATH - 1);
            target_dir[MAX_PATH - 1] = '\0';
            hop_worked = 1;
        } else {
            ParsedCommand hop_cmd = { .tokens = NULL, .count = 0, .valid = 1 };
            hop_cmd.count = 2;
            hop_cmd.tokens = malloc(2 * sizeof(char*));
            if (!hop_cmd.tokens) return;
            hop_cmd.tokens[0] = strdup("hop");
            hop_cmd.tokens[1] = strdup(dir_arg);
            if (!hop_cmd.tokens[0] || !hop_cmd.tokens[1]) {
                for (size_t i = 0; i < hop_cmd.count; i++) free(hop_cmd.tokens[i]);
                free(hop_cmd.tokens);
                return;
            }
            hop_worked = execute_hop(hop_cmd);
            for (size_t i = 0; i < hop_cmd.count; i++) free(hop_cmd.tokens[i]);
            free(hop_cmd.tokens);
            if (hop_worked) {
                strncpy(target_dir, current_dir, MAX_PATH - 1);
                target_dir[MAX_PATH - 1] = '\0';
            }
        }
    } else {
        strncpy(target_dir, current_dir, MAX_PATH - 1);
        target_dir[MAX_PATH - 1] = '\0';
        hop_worked = 1;
    }

    if (hop_worked) {
        DIR *dir = opendir(target_dir);
        if (dir == NULL) {
            if (dir_arg != NULL && strcmp(dir_arg, "~") != 0 && strcmp(dir_arg, "-") != 0) {
                chdir(saved_cwd);
                strncpy(current_dir, saved_cwd, MAX_PATH - 1);
                current_dir[MAX_PATH - 1] = '\0';
                strncpy(prev_dir, saved_prev_dir, MAX_PATH - 1);
                prev_dir[MAX_PATH - 1] = '\0';
            }
            write(STDOUT_FILENO, "No such directory!\n", 19);
            return;
        }

        char **entries = NULL;
        size_t entry_count = 0;
        struct dirent *entry;
        while ((entry = readdir(dir)) != NULL) {
            if (show_hidden || entry->d_name[0] != '.') {
                entries = realloc(entries, (entry_count + 1) * sizeof(char*));
                if (!entries) {
                    closedir(dir);
                    if (dir_arg != NULL && strcmp(dir_arg, "~") != 0 && strcmp(dir_arg, "-") != 0) {
                        chdir(saved_cwd);
                        strncpy(current_dir, saved_cwd, MAX_PATH - 1);
                        current_dir[MAX_PATH - 1] = '\0';
                        strncpy(prev_dir, saved_prev_dir, MAX_PATH - 1);
                        prev_dir[MAX_PATH - 1] = '\0';
                    }
                    return;
                }
                entries[entry_count] = strdup(entry->d_name);
                if (!entries[entry_count]) {
                    for (size_t j = 0; j < entry_count; j++) free(entries[j]);
                    free(entries);
                    closedir(dir);
                    if (dir_arg != NULL && strcmp(dir_arg, "~") != 0 && strcmp(dir_arg, "-") != 0) {
                        chdir(saved_cwd);
                        strncpy(current_dir, saved_cwd, MAX_PATH - 1);
                        current_dir[MAX_PATH - 1] = '\0';
                        strncpy(prev_dir, saved_prev_dir, MAX_PATH - 1);
                        prev_dir[MAX_PATH - 1] = '\0';
                    }
                    return;
                }
                entry_count++;
            }
        }

        closedir(dir);

        if (dir_arg != NULL && strcmp(dir_arg, "~") != 0 && strcmp(dir_arg, "-") != 0) {
            chdir(saved_cwd);
            strncpy(current_dir, saved_cwd, MAX_PATH - 1);
            current_dir[MAX_PATH - 1] = '\0';
            strncpy(prev_dir, saved_prev_dir, MAX_PATH - 1);
            prev_dir[MAX_PATH - 1] = '\0';
        }

        qsort(entries, entry_count, sizeof(char*), compare_entries);
        if (line_format) {
            for (size_t j = 0; j < entry_count; j++) {
                write(STDOUT_FILENO, entries[j], strlen(entries[j]));
                write(STDOUT_FILENO, "\n", 1);
            }
        } 
        else {
            for (size_t j = 0; j < entry_count; j++) {
                write(STDOUT_FILENO, entries[j], strlen(entries[j]));
                if (j < entry_count - 1) {
                    write(STDOUT_FILENO, " ", 1);
                }
            }
            write(STDOUT_FILENO, "\n", 1);
        }

        for (size_t j = 0; j < entry_count; j++) {
            free(entries[j]);
        }
        free(entries);
    } else {
        chdir(saved_cwd);
        strncpy(current_dir, saved_cwd, MAX_PATH - 1);
        current_dir[MAX_PATH - 1] = '\0';
        strncpy(prev_dir, saved_prev_dir, MAX_PATH - 1);
        prev_dir[MAX_PATH - 1] = '\0';
        return;
    }
}