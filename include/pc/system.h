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

/*
 * Reads a whole file into text and ends it with a 0. path is UTF-8, also on
 * Windows. False if it cannot be read or does not fit in size bytes.
 */
bool pc_read_text_file(const char *path, char *text, size_t size);

#endif
