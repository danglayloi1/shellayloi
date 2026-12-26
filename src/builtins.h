#pragma once
#include "shell.h"

int builtin_exit(const Args &words);
int builtin_cd(const Args &words);
int builtin_export(const Args &words);
int builtin_unset(const Args &words);

extern const std::unordered_map<std::string, Builtin> builtins;

const Builtin *find_builtin(const std::string &name);