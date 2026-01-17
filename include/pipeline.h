#ifndef PIPELINE_H
#define PIPELINE_H

#include "shell.h"
#include "parser.h"
void execute_pipeline(ParsedCommand *cmd, char *input, int pipe_count);

#endif
