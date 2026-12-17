#pragma once
#include <string>
#include <vector>
#include <functional>

using Args = std::vector<std::string>;
using Builtin = std::function<int(const Args&)>;

extern int last_status;