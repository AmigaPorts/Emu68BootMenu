// SPDX-License-Identifier: MPL-2.0
#include "boot.h"
#include "Emu68BootOnce.h"
#include <dos/dosextens.h>
#include <proto/dos.h>
#include <proto/exec.h>
#include <string.h>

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
