// SPDX-License-Identifier: MPL-2.0
#include "boot.h"
#include "Emu68BootOnce.h"
#include <dos/dosextens.h>
#include <dos/filehandler.h>
#include <libraries/expansionbase.h>
#include <proto/dos.h>
#include <proto/exec.h>
#include <string.h>

static BOOL bootable(const struct ExpansionBase* expansion, const struct DosList* device)
{
    BOOL found = FALSE;

    Forbid();

    for (struct Node* node = expansion->MountList.lh_Head; node->ln_Succ; node = node->ln_Succ) {
        if (node->ln_Type == NT_BOOTNODE && node->ln_Pri > -128 && ((struct BootNode*)node)->bn_DeviceNode == device) {
            found = TRUE;
            break;
        }
    }

    Permit();
    return found;
}

void discoverDisks(struct Config* config)
{
    struct ExpansionBase* expansion = (APTR)OpenLibrary("expansion.library", 37);
    BPTR system = Lock("SYS:", ACCESS_READ);

    if (expansion && system) {
        struct FileLock* root = BADDR(system);
        ULONG flags = LDF_READ | LDF_DEVICES | LDF_VOLUMES;
        struct DosList* list = LockDosList(flags);
        struct DosList* device = list;

        // Match mounted volumes without opening empty drives or issuing requesters.
        while ((device = NextDosEntry(device, LDF_DEVICES))) {
            if (!device->dol_Task || device->dol_Task == root->fl_Task || !bootable(expansion, device)) {
                continue;
            }

            struct DosList* volume = list;

            while ((volume = NextDosEntry(volume, LDF_VOLUMES))) {
                if (volume->dol_Task != device->dol_Task) {
                    continue;
                }

                const UBYTE* name = BADDR(device->dol_Name);
                const UBYTE* title = BADDR(volume->dol_Name);

                if (name && name[0] && name[0] <= DEVICE_LENGTH && title && title[0] && title[0] <= LABEL_LENGTH) {
                    char disk[DEVICE_LENGTH + 2], label[LABEL_LENGTH + 1];

                    memcpy(disk, name + 1, name[0]);
                    disk[name[0]] = ':';
                    disk[name[0] + 1] = 0;
                    memcpy(label, title + 1, title[0]);
                    label[title[0]] = 0;
                    appendEntry(config, disk, label);
                }

                break;
            }
        }

        UnLockDosList(flags);
    }

    if (system) {
        UnLock(system);
    }

    if (expansion) {
        CloseLibrary((struct Library*)expansion);
    }
}

static BOOL diskPresent(const char* device)
{
    struct DosList* list = LockDosList(LDF_READ | LDF_DEVICES);
    BOOL found = FindDosEntry(list, device, LDF_DEVICES) != NULL;
    UnLockDosList(LDF_READ | LDF_DEVICES);
    return found;
}

// A loader reads its files relative to the selected volume. Keep SYS: and
// the boot partition's assigns intact in case it returns to the caller.
static LONG runLoader(const struct Entry* entry, BPTR target)
{
    BPTR previous = CurrentDir(target);
    BPTR segment = LoadSeg(entry->loader);
    LONG result = RETURN_FAIL;

    if (segment) {
        char args[ARGUMENT_LENGTH + 2];
        size_t length = strlen(entry->arguments);

        memcpy(args, entry->arguments, length);
        args[length++] = '\n';
        args[length] = 0;

        result = RunCommand(segment, 32768, args, length);
        UnLoadSeg(segment);
    } else {
        PrintFault(IoErr(), entry->loader);
    }

    UnLock(CurrentDir(previous));
    return result;
}

LONG bootDevice(const struct Entry* entry)
{
    const char* disk = entry->device;
    char device[DEVICE_LENGTH + 1];
    size_t length = strlen(disk) - 1;

    memcpy(device, disk, length);
    device[length] = 0;

    if (!diskPresent(device)) {
        PrintFault(ERROR_DEVICE_NOT_MOUNTED, disk);
        return RETURN_FAIL;
    }

    BPTR target = Lock(disk, ACCESS_READ);

    if (!target) {
        PrintFault(IoErr(), disk);
        return RETURN_FAIL;
    }

    if (entry->loader[0]) {
        return runLoader(entry, target);
    }

    BPTR current = Lock("SYS:", ACCESS_READ);
    BOOL same = current && SameLock(target, current) == LOCK_SAME;

    UnLock(current);
    UnLock(target);

    if (same) {
        return RETURN_OK;
    }

    // Do not retry an unattended selection if the requested drive failed
    // to boot and Kickstart returned to the menu partition.
    if (!current || FindResident(RESIDENT_NAME)) {
        puts("Boot device switch failed. Check the bootable flag and disk name.");
        return RETURN_FAIL;
    }

    ULONG size = sizeof(struct BootRequest) + Emu68BootOnce_len;
    struct BootRequest* request = AllocMem(size, MEMF_KICK | MEMF_PUBLIC | MEMF_CLEAR | MEMF_REVERSE);

    if (!request) {
        PrintFault(ERROR_NO_FREE_STORE, "Emu68BootMenu");
        return RETURN_FAIL;
    }

    strcpy(request->name, RESIDENT_NAME);
    strcpy(request->device, device);
    CopyMem(Emu68BootOnce, request->code, Emu68BootOnce_len);

    struct Resident* resident = &request->resident;
    resident->rt_MatchWord = RTC_MATCHWORD;
    resident->rt_MatchTag = resident;
    resident->rt_EndSkip = (UBYTE*)request + size;
    resident->rt_Flags = RTF_COLDSTART;
    resident->rt_Version = 1;
    resident->rt_Type = NT_UNKNOWN;
    resident->rt_Pri = -49;
    resident->rt_Name = request->name;
    resident->rt_IdString = request->name;
    resident->rt_Init = request->code;

    request->memory.ml_NumEntries = 1;
    request->memory.ml_ME[0].me_Addr = request;
    request->memory.ml_ME[0].me_Length = size;
    request->tags[0] = (ULONG)resident;

    Forbid();
    request->memory.ml_Node.ln_Succ = SysBase->KickMemPtr;
    request->tags[1] = SysBase->KickTagPtr ? (ULONG)SysBase->KickTagPtr | 0x80000000UL : 0;
    SysBase->KickMemPtr = &request->memory;
    SysBase->KickTagPtr = request->tags;
    SysBase->KickCheckSum = (APTR)SumKickData();
    CacheClearU();
    Permit();
    ColdReboot();

    return RETURN_FAIL;
}
