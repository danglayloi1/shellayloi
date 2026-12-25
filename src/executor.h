#pragma once
#include "parser.h"
#include "shell.h"
#include <signal.h>

int run_list(const List &list);
void set_job_signals(sighandler_t action);
int decode_status(int status);