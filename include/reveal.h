#ifndef REVEAL_H
#define REVEAL_H

#include "parser.h"


void execute_reveal(ParsedCommand cmd,char *input_file, char *output_file, int output_append,int is_background);
#endif