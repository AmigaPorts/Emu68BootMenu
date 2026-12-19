// SPDX-License-Identifier: MPL-2.0
#ifndef EMU68BOOTMENU_CONFIG_H
#define EMU68BOOTMENU_CONFIG_H

#include <stdio.h>

#define DEVICE_LENGTH 31
#define LABEL_LENGTH 127
#define LOADER_LENGTH 255
#define ARGUMENT_LENGTH 255

struct Entry {
    char device[DEVICE_LENGTH + 2];
    char label[LABEL_LENGTH + 1];
    char loader[LOADER_LENGTH + 1];
    char arguments[ARGUMENT_LENGTH + 1];
};

struct Config {
    struct Entry* entries;
    unsigned count;
    unsigned initial;
    long timeout;
};

int readConfig(FILE* file, struct Config* config);
int appendEntry(struct Config* config, char* device, const char* label);

#endif
