#ifndef PARSER_H
#define PARSER_H

#include <stddef.h>
#include <string.h>
#include <ctype.h>

typedef struct {
    char** tokens;  
    size_t count;   
    int valid;     
} ParsedCommand;


ParsedCommand parse_shell_cmd(char* input);

#endif