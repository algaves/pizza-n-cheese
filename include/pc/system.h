#ifndef PC_SYSTEM_H
#define PC_SYSTEM_H

#include <stdbool.h>
#include <stddef.h>

/*
 * Initializes video and events. Prints the reason on failure. Input and audio
 * start their own subsystems; pc_uninstall_system shuts everything down, so
 * call it last.
 */
bool pc_install_system(void);
void pc_uninstall_system(void);

/* Seconds since pc_install_system. */
double pc_get_time(void);

/*
 * Writes the path of assets/<name>, next to the executable (or in the web
 * build's preloaded files). False if it does not fit.
 */
bool pc_get_asset_path(char *path, size_t size, const char *name);

#endif
