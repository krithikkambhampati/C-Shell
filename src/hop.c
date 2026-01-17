#include "../include/hop.h"
#include "../include/shell.h"
#include <stdio.h>
#include <string.h>
#include <unistd.h>

int execute_hop(ParsedCommand cmd) {
    char temp_prev_dir[MAX_PATH];
    strncpy(temp_prev_dir, current_dir, MAX_PATH - 1);
    temp_prev_dir[MAX_PATH - 1] = '\0';

    int chdir_result = 0;
    if (cmd.count == 1) {
        chdir_result = chdir(home_dir);
        if (chdir_result == 0) {
            strncpy(current_dir, home_dir, MAX_PATH - 1);
            current_dir[MAX_PATH - 1] = '\0';
            strncpy(prev_dir, temp_prev_dir, MAX_PATH - 1);
            prev_dir[MAX_PATH - 1] = '\0';
        }
    } else {
        for(int i=1;i<(int)cmd.count;i++){
        char *path = cmd.tokens[i];
        if (strcmp(path, "~") == 0) {
            chdir_result = chdir(home_dir);
            if (chdir_result == 0) {
                strncpy(current_dir, home_dir, MAX_PATH - 1);
                current_dir[MAX_PATH - 1] = '\0';
                strncpy(prev_dir, temp_prev_dir, MAX_PATH - 1);
                prev_dir[MAX_PATH - 1] = '\0';
            }
        } else if (strcmp(path, "-") == 0) {
            if (prev_dir[0] == '\0') {
                write(STDOUT_FILENO, "No previous directory!\n", 23);
                return 0;
            }
            chdir_result = chdir(prev_dir);
            if (chdir_result == 0) {
                strncpy(current_dir, prev_dir, MAX_PATH - 1);
                current_dir[MAX_PATH - 1] = '\0';
                strncpy(prev_dir, temp_prev_dir, MAX_PATH - 1);
                prev_dir[MAX_PATH - 1] = '\0';
            }
        } else {
            chdir_result = chdir(path);
            if (chdir_result == 0) {
                if (getcwd(current_dir, MAX_PATH) == NULL) {
                    write(STDOUT_FILENO, "Error: Could not update current directory\n", 41);
                    strncpy(current_dir, temp_prev_dir, MAX_PATH - 1);
                    current_dir[MAX_PATH - 1] = '\0';
                    return 0;
                }
                strncpy(prev_dir, temp_prev_dir, MAX_PATH - 1);
                prev_dir[MAX_PATH - 1] = '\0';
            }
        }
        }
    }

    if (chdir_result != 0) {
        write(STDOUT_FILENO, "No such directory!\n", 19);
        return 0;
    }
    return 1;
}