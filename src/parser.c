#include "../include/parser.h"
#include <stdlib.h>
#include <unistd.h>
#include <stdio.h>
#include <string.h>

typedef struct {
    char** tokens;
    size_t count;
    size_t pos;
} TokenList;

static void tokenize(TokenList* list, char* input);
static int parse_shell_cmd_tokens(TokenList* list);
static int parse_cmd_group(TokenList* list);
static int parse_atomic(TokenList* list);
static int parse_input(TokenList* list);
static int parse_output(TokenList* list);
static int is_name(const char* token);
static void free_tokens(TokenList* list);

ParsedCommand parse_shell_cmd(char* input) {
    ParsedCommand result = {NULL, 0, 0};
    TokenList list = {NULL, 0, 0};
    tokenize(&list, input);
    
    result.valid = parse_shell_cmd_tokens(&list);
    if (result.valid && list.pos != list.count) result.valid = 0;
    // Transfer tokens to result
    result.tokens = list.tokens;
    result.count = list.count;
    list.tokens = NULL; // Prevent double free
    list.count = 0;

    free_tokens(&list);
    return result;
}

static void tokenize(TokenList* list, char* input) {
    list->tokens = NULL;
    list->count = 0;
    list->pos = 0;

    char* input_copy = strdup(input);
    if (!input_copy) return;

    char* ptr = input_copy;
    while (*ptr && isspace(*ptr)) ptr++;

    while (*ptr) {
        char* start = ptr;
        if (*ptr == '|' || *ptr == '&' || *ptr == ';') {
            list->tokens = realloc(list->tokens, (list->count + 1) * sizeof(char*));
            if (!list->tokens) { free(input_copy); return; }
            list->tokens[list->count] = strndup(ptr, 1);
            if (!list->tokens[list->count]) { free(input_copy); return; }
            list->count++;
            ptr++;
        } else if (*ptr == '>') {
            size_t len = (*ptr && *(ptr + 1) == '>') ? 2 : 1;
            list->tokens = realloc(list->tokens, (list->count + 1) * sizeof(char*));
            if (!list->tokens) { free(input_copy); return; }
            list->tokens[list->count] = strndup(ptr, len);
            if (!list->tokens[list->count]) { free(input_copy); return; }
            list->count++;
            ptr += len;
        } else if (*ptr == '<') {
            list->tokens = realloc(list->tokens, (list->count + 1) * sizeof(char*));
            if (!list->tokens) { free(input_copy); return; }
            list->tokens[list->count] = strndup(ptr, 1);
            if (!list->tokens[list->count]) { free(input_copy); return; }
            list->count++;
            ptr++;
        } else {
            while (*ptr && !isspace(*ptr)) {
                if (*ptr == '|' || *ptr == '&' || *ptr == ';' || *ptr == '<' || (*ptr == '>' && *(ptr + 1) != '>') || (*ptr == '>' && *(ptr + 1) == '>')) {
                    if (ptr > start) {
                        list->tokens = realloc(list->tokens, (list->count + 1) * sizeof(char*));
                        if (!list->tokens) { free(input_copy); return; }
                        list->tokens[list->count] = strndup(start, ptr - start);
                        if (!list->tokens[list->count]) { free(input_copy); return; }
                        list->count++;
                    }
                    start = ptr;
                    if (*ptr == '>') {
                        size_t len = (*(ptr + 1) == '>') ? 2 : 1;
                        list->tokens = realloc(list->tokens, (list->count + 1) * sizeof(char*));
                        if (!list->tokens) { free(input_copy); return; }
                        list->tokens[list->count] = strndup(ptr, len);
                        if (!list->tokens[list->count]) { free(input_copy); return; }
                        list->count++;
                        ptr += len;
                    } else {
                        list->tokens = realloc(list->tokens, (list->count + 1) * sizeof(char*));
                        if (!list->tokens) { free(input_copy); return; }
                        list->tokens[list->count] = strndup(ptr, 1);
                        if (!list->tokens[list->count]) { free(input_copy); return; }
                        list->count++;
                        ptr++;
                    }
                    start = ptr;
                    continue;
                }
                ptr++;
            }
            if (ptr > start) {
                list->tokens = realloc(list->tokens, (list->count + 1) * sizeof(char*));
                if (!list->tokens) { free(input_copy); return; }
                list->tokens[list->count] = strndup(start, ptr - start);
                if (!list->tokens[list->count]) { free(input_copy); return; }
                list->count++;
            }
        }
        while (*ptr && isspace(*ptr)) ptr++;
    }
    free(input_copy);
}

static void free_tokens(TokenList* list) {
    for (size_t i = 0; i < list->count; i++) {
        free(list->tokens[i]);
    }
    free(list->tokens);
    list->tokens = NULL;
    list->count = 0;
    list->pos = 0;
}

static int is_name(const char* token) {
    if (!token || !*token) return 0;
    for (size_t i = 0; token[i]; i++) {
        if (token[i] == '|' || token[i] == '&' || token[i] == ';' || token[i] == '<' || token[i] == '>') {
            return 0;
        }
    }
    return 1;
}

static int parse_input(TokenList* list) {
    if (list->pos >= list->count || strcmp(list->tokens[list->pos], "<") != 0) {
        return 0;
    }
    list->pos++;
    if (list->pos >= list->count || !is_name(list->tokens[list->pos])) {
        return -1; // Indicate incomplete input redirection
    }
    list->pos++;
    return 1;
}

static int parse_output(TokenList* list) {
    if (list->pos >= list->count || (strcmp(list->tokens[list->pos], ">") != 0 && strcmp(list->tokens[list->pos], ">>") != 0)) {
        return 0;
    }
    list->pos++;
    if (list->pos >= list->count || !is_name(list->tokens[list->pos])) {
        return -1; // Indicate incomplete output redirection
    }
    list->pos++;
    return 1;
}

static int parse_atomic(TokenList* list) {
    if (list->pos >= list->count || !is_name(list->tokens[list->pos])) {
        return 0;
    }
    list->pos++;
    while (list->pos < list->count) {
        int valid = 0;
        if (is_name(list->tokens[list->pos])) {
            list->pos++;
            valid = 1;
        } else {
            int input_result = parse_input(list);
            int output_result = parse_output(list);
            if (input_result == -1 || output_result == -1) {
                return 0; // Fail if redirection is incomplete
            }
            if (input_result == 1 || output_result == 1) {
                valid = 1;
            }
        }
        if (!valid) {
            break; // Break for tokens like | to be handled by parse_cmd_group
        }
    }
    return 1;
}

static int parse_cmd_group(TokenList* list) {
    if (!parse_atomic(list)) {
        return 0;
    }
    while (list->pos < list->count && strcmp(list->tokens[list->pos], "|") == 0) {
        list->pos++;
        if (!parse_atomic(list)) {
            return 0;
        }
    }
    return 1;
}

static int parse_shell_cmd_tokens(TokenList* list) {
    if (list->pos >= list->count) {
        return 1; // Empty input is valid
    }
    // First cmd_group
    if (!parse_cmd_group(list)) {
        return 0;
    }

    // Zero or more: (& | ;) cmd_group
    while (list->pos < list->count) {
        if (strcmp(list->tokens[list->pos], ";") == 0) {
            // Semicolon MUST be followed by a cmd_group
            list->pos++;
            if (!parse_cmd_group(list)) {
                return 0; // reject if nothing valid after ;
            }
        } else if (strcmp(list->tokens[list->pos], "&") == 0) {
            // Check if this is the final optional &
            if (list->pos + 1 == list->count) {
                list->pos++;
                return 1; // trailing & is fine
            }
            // Otherwise must be followed by a cmd_group
            list->pos++;
            if (!parse_cmd_group(list)) {
                return 0;
            }
        } else {
            break;
        }
    }

    return 1;
}