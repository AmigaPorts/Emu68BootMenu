// SPDX-License-Identifier: MPL-2.0
#include "boot.h"
#include <dos/filehandler.h>
#include <libraries/expansionbase.h>
#include <stddef.h>

#define __NOLIBBASE__
#include <proto/exec.h>

static inline BOOL matches(const UBYTE* name, const char* device)
{
    if (!name || !name[0] || name[0] > DEVICE_LENGTH) {
        return FALSE;
    }

    for (unsigned i = 0; i < name[0]; ++i) {
        UBYTE c = name[i + 1];

        if (c >= 'a' && c <= 'z') {
            c -= 'a' - 'A';
        }

        if (device[i] != c) {
            return FALSE;
        }
    }

    return device[name[0]] == 0;
}

// Runs once during InitCode, after the disk drivers and before Kickstart's
// early startup menu. Only this boot's in-memory list changes.
APTR __attribute__((section(".text.entry"))) selectDevice(ULONG seglist asm("a0"), struct ExecBase* SysBase asm("a6"))
{
    (void)seglist;
    const struct Resident* resident = FindResident(RESIDENT_NAME);

    if (!resident || resident->rt_Init != (APTR)selectDevice) {
        return NULL;
    }

    struct BootRequest* request = (APTR)((UBYTE*)resident - offsetof(struct BootRequest, resident));
    struct ExpansionBase* expansion = (APTR)OpenLibrary("expansion.library", 37);

    if (expansion && request->device[0]) {
        Forbid();

        for (struct Node* node = expansion->MountList.lh_Head; node->ln_Succ; node = node->ln_Succ) {
            struct DeviceNode* device = ((struct BootNode*)node)->bn_DeviceNode;

            if (node->ln_Type == NT_BOOTNODE && device && matches(BADDR(device->dn_Name), request->device)) {
                Remove(node);
                node->ln_Pri = 127;
                AddHead(&expansion->MountList, node);
                break;
            }
        }

        Permit();
    }

    if (expansion) {
        CloseLibrary((struct Library*)expansion);
    }

    // Exec still references this Resident for the current boot. Remove only
    // our reservation for the next one, preserving the previous chains.
    Forbid();
    request->device[0] = 0;

    if (SysBase->KickTagPtr == request->tags && SysBase->KickMemPtr == &request->memory) {
        SysBase->KickTagPtr = (APTR)(request->tags[1] & 0x7fffffffUL);
        SysBase->KickMemPtr = request->memory.ml_Node.ln_Succ;
    }

    SysBase->KickCheckSum = (APTR)SumKickData();
    Permit();

    return &request->resident;
}
