#pragma once
#include "shell.h"
#include <vector>

std::vector<std::string> expand_fields(const std::string &raw, bool split = true);
std::string lookup(const std::string &name);