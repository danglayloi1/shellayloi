#include "plugin_api.h"
#include <cstdio>

static int hello(int argc, char **argv) {
    if (argc > 1) printf("hello from a plugin, %s\n", argv[1]);
    else          printf("hello from a plugin\n");
    return 0;
}

extern "C" void shellayloi_plugin_init(shellayloi_register_fn reg) {
    reg("hello", hello);
}