#pragma once
#include "shell.h"

bool valid_name(const std::string &w);
int builtin_exit(const Args &words);
int builtin_cd(const Args &words);
int builtin_export(const Args &words);
int builtin_unset(const Args &words);

extern const std::unordered_map<std::string, Builtin> builtins;