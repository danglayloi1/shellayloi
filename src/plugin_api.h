#pragma once
#ifdef __cplusplus
extern "C" {
#endif

typedef int  (*shellayloi_builtin_fn)(int argc, char **argv);
typedef void (*shellayloi_register_fn)(const char *name, shellayloi_builtin_fn fn);

void shellayloi_plugin_init(shellayloi_register_fn reg);

#ifdef __cplusplus
}
#endif