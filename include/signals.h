#ifndef SIGNALS_H
#define SIGNALS_H

#include <sys/types.h>

void setup_signal_handlers(void);

int handle_eof(char *input); // for ctrl D

int process_pending_signals(void); 
void set_foreground_pgid(pid_t pgid);
void set_foreground_command(const char *cmd);

#endif
