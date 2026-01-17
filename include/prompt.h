#ifndef PROMPT_H
#define PROMPT_H

#include <unistd.h> 
#include <string.h> 

void display_directory(void);
char* get_formatted_cwd(void);
void display_hostname(void);
void display_prompt(void);

#endif