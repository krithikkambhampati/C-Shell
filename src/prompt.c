#include "../include/prompt.h"
#include "../include/shell.h"
#include <unistd.h>
#include <pwd.h>
#include <stdio.h>
#include <string.h>

char* get_formatted_cwd(void) {
    if (current_dir[0] == '\0') {
        return strdup("/unknown");
    }

    size_t home_len = strlen(home_dir);
    if (home_len > 0 && strncmp(current_dir, home_dir, home_len) == 0 && 
        (current_dir[home_len] == '/' || current_dir[home_len] == '\0')) {
        char *result = malloc(MAX_PATH);
        if (result == NULL) {
            return strdup(current_dir);
        }
        result[0] = '~';
        strcpy(result + 1, current_dir + home_len);
        return result;
    }
    return strdup(current_dir);
}

void display_directory(void) {
    char *cwd = get_formatted_cwd();
    write(STDOUT_FILENO, cwd, strlen(cwd));
    free(cwd);
}

void display_username(void) {
    struct passwd *pw = getpwuid(getuid());
    if (pw == NULL) {
        write(STDOUT_FILENO, "unknown", 7);
    } else {
        write(STDOUT_FILENO, pw->pw_name, strlen(pw->pw_name));
    }
}

void display_hostname(void) {
    char hostname[256];
    if (gethostname(hostname, sizeof(hostname)) != 0) {
        write(STDOUT_FILENO, "unknown", 7);
    } else {
        write(STDOUT_FILENO, hostname, strlen(hostname));
    }
}

void display_prompt(void) {
    char prompt[512];
    size_t pos = 0;
    
    prompt[pos++] = '<';
    
    struct passwd *pw = getpwuid(getuid());
    if (pw != NULL) {
        size_t len = strlen(pw->pw_name);
        if (pos + len < sizeof(prompt) - 1) {
            memcpy(prompt + pos, pw->pw_name, len);
            pos += len;
        }
    } else {
        const char *unknown = "unknown";
        size_t len = strlen(unknown);
        if (pos + len < sizeof(prompt) - 1) {
            memcpy(prompt + pos, unknown, len);
            pos += len;
        }
    }
    
    if (pos < sizeof(prompt) - 1) prompt[pos++] = '@';
    char hostname[256];
    if (gethostname(hostname, sizeof(hostname)) == 0) {
        size_t len = strlen(hostname);
        if (pos + len < sizeof(prompt) - 1) {
            memcpy(prompt + pos, hostname, len);
            pos += len;
        }
    } else {
        const char *unknown = "unknown";
        size_t len = strlen(unknown);
        if (pos + len < sizeof(prompt) - 1) {
            memcpy(prompt + pos, unknown, len);
            pos += len;
        }
    }
    
    if (pos < sizeof(prompt) - 1) prompt[pos++] = ':';
    
    char *cwd = get_formatted_cwd();
    if (cwd) {
        size_t len = strlen(cwd);
        if (pos + len < sizeof(prompt) - 1) {
            memcpy(prompt + pos, cwd, len);
            pos += len;
        }
        free(cwd);
    }
    
    if (pos + 2 < sizeof(prompt)) {
        prompt[pos++] = '>';
        prompt[pos++] = ' ';
    }
    
    write(STDOUT_FILENO, prompt, pos);
    fsync(STDOUT_FILENO);  
}
