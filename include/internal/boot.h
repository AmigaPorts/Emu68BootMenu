// SPDX-License-Identifier: MPL-2.0
#ifndef EMU68BOOTMENU_BOOT_H
#define EMU68BOOTMENU_BOOT_H

#include <exec/execbase.h>
#include <exec/memory.h>
#include <exec/resident.h>

#include "config.h"
#define RESIDENT_NAME "Emu68BootMenu.once"

struct BootRequest {
    struct MemList memory;
    ULONG tags[2];
    struct Resident resident;
    char name[sizeof(RESIDENT_NAME)];
    char device[DEVICE_LENGTH + 1];
    UWORD code[];
};

LONG bootDevice(const struct Entry* entry);
void discoverDisks(struct Config* config);

#endif
