#ifndef EXECUTE_H
#define EXECUTE_H

#include <stdio.h>

void execute_external(char **tokens, size_t count, char *input_file, char *output_file, int output_append, int is_background);

#endif