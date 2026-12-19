// SPDX-License-Identifier: MPL-2.0
#include "config.h"
#include <assert.h>
#include <stdlib.h>
#include <string.h>

static int parse(const char* text, struct Config* config)
{
    FILE* file = tmpfile();
    assert(file);
    assert(fputs(text, file) >= 0);
    rewind(file);

    int error = readConfig(file, config);

    fclose(file);
    return error;
}

int main(void)
{
    struct Config config;
    assert(!parse("# Test\r\n default SD1:\r\ntimeout 0\nDH0:  First system\nsd1:\tRescue disk  ", &config));
    assert(config.count == 2 && config.initial == 1 && config.timeout == 0);
    assert(!strcmp(config.entries[1].device, "SD1:"));
    assert(!strcmp(config.entries[1].label, "Rescue disk"));
    free(config.entries);

    assert(!parse("DH0: Main\nDH1: Other\nloader dh1: Boot:C/My Loader\n", &config));
    assert(!config.entries[0].loader[0]);
    assert(!strcmp(config.entries[1].loader, "Boot:C/My Loader"));
    assert(!config.entries[1].arguments[0]);
    free(config.entries);

    assert(!parse("DH0: Main\nDH1: Other\nloader DH1: Boot:C/My Loader\nargs dh1: --boot \"My Layout\"\n", &config));
    assert(!config.entries[0].arguments[0]);
    assert(!strcmp(config.entries[1].arguments, "--boot \"My Layout\""));
    char duplicate[] = "dh1:", extra[] = "usb0:";
    assert(!appendEntry(&config, duplicate, "Other label"));
    assert(appendEntry(&config, extra, "Removable disk"));
    assert(config.count == 3 && config.initial == 0 && config.timeout == 10);
    assert(!strcmp(config.entries[1].label, "Other"));
    assert(!strcmp(config.entries[1].loader, "Boot:C/My Loader"));
    assert(!strcmp(config.entries[1].arguments, "--boot \"My Layout\""));
    assert(!strcmp(config.entries[2].device, "USB0:"));
    assert(!strcmp(config.entries[2].label, "Removable disk"));
    assert(!config.entries[2].loader[0] && !config.entries[2].arguments[0]);
    free(config.entries);

    assert(!parse("Disk-1: Custom OS\n", &config));
    assert(config.count == 1 && config.initial == 0 && config.timeout == 10);
    free(config.entries);

    const char* invalid[] = {"", "DH0:   ", "DH0 No colon", "BAD:PATH Test", "BAD/NAME: Test", "DH0: A\ndh0: B",
        "timeout -1\nDH0: A", "timeout 1s\nDH0: A", "timeout 1\ntimeout 2\nDH0: A", "default SD1:\nDH0: A",
        "default SD1:\ndefault DH0:\nDH0: A", "timeout 99999999999999999\nDH0: A",
        "DH0: Main\nloader DH1: C:Run", "DH0: Main\nloader DH0:", "DH0: Main\nloader DH0: a\nloader dh0: b",
        "DH0: Main\nargs DH0: arg", "DH0: Main\nloader DH0: a\nargs DH0:",
        "DH0: Main\nloader DH0: a\nargs DH0: arg\nargs dh0: arg2"};

    for (size_t i = 0; i < sizeof(invalid) / sizeof(*invalid); ++i) {
        assert(parse(invalid[i], &config));
        free(config.entries);
    }

    char line[300];
    memset(line, 'x', sizeof(line));
    memcpy(line, "DH0: ", 5);
    line[sizeof(line) - 1] = 0;
    assert(parse(line, &config));
    free(config.entries);
    return 0;
}
