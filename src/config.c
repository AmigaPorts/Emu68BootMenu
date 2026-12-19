// SPDX-License-Identifier: MPL-2.0
#include "config.h"
#include <ctype.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>

static int deviceName(char* name)
{
    size_t length = strlen(name);

    if (length < 2 || length > DEVICE_LENGTH + 1 || name[length - 1] != ':') {
        return 0;
    }

    for (size_t i = 0; i < length - 1; ++i) {
        unsigned char c = name[i];

        if (!isgraph(c) || c == ':' || c == '/') {
            return 0;
        }

        name[i] = toupper(c);
    }

    return 1;
}

static int findEntry(const struct Config* config, const char* name)
{
    for (unsigned i = 0; i < config->count; ++i) {
        if (!strcmp(config->entries[i].device, name)) {
            return i;
        }
    }

    return -1;
}

int appendEntry(struct Config* config, char* device, const char* label)
{
    if (!deviceName(device) || findEntry(config, device) >= 0 || !*label || strlen(label) > LABEL_LENGTH) {
        return 0;
    }

    struct Entry* entries = realloc(config->entries, (config->count + 1) * sizeof(*entries));

    if (!entries) {
        return 0;
    }

    config->entries = entries;
    struct Entry* entry = &entries[config->count++];

    strcpy(entry->device, device);
    strcpy(entry->label, label);
    entry->loader[0] = 0;
    entry->arguments[0] = 0;
    return 1;
}

int readConfig(FILE* file, struct Config* config)
{
    char line[256];
    char preferred[DEVICE_LENGTH + 2] = "";
    int number = 0;
    int hasTimeout = 0;

    *config = (struct Config){.timeout = 10};

    while (fgets(line, sizeof(line), file)) {
        ++number;

        if (!strchr(line, '\n') && !feof(file)) {
            return number;
        }

        size_t length = strlen(line);

        while (length && isspace((unsigned char)line[length - 1])) {
            line[--length] = 0;
        }

        char* key = line + strspn(line, " \t");

        if (!*key || *key == '#') {
            continue;
        }

        char* value = key + strcspn(key, " \t");

        if (!*value) {
            return number;
        }

        *value++ = 0;
        value += strspn(value, " \t");

        if (!strcmp(key, "timeout")) {
            char* end;
            errno = 0;
            long seconds = strtol(value, &end, 10);

            if (hasTimeout || errno || *end || seconds < 0 || seconds > 86400) {
                return number;
            }

            hasTimeout = 1;
            config->timeout = seconds;
        } else if (!strcmp(key, "default")) {
            if (*preferred || !deviceName(value)) {
                return number;
            }

            strcpy(preferred, value);
        } else if (!strcmp(key, "loader") || !strcmp(key, "args")) {
            char* text = value + strcspn(value, " \t");

            if (!*text) {
                return number;
            }

            *text++ = 0;
            text += strspn(text, " \t");

            if (!deviceName(value) || !*text) {
                return number;
            }

            int index = findEntry(config, value);

            if (index < 0) {
                return number;
            }

            struct Entry* entry = &config->entries[index];

            if (!strcmp(key, "loader")) {
                if (entry->loader[0] || strlen(text) > LOADER_LENGTH) {
                    return number;
                }

                strcpy(entry->loader, text);
            } else {
                if (!entry->loader[0] || entry->arguments[0] || strlen(text) > ARGUMENT_LENGTH) {
                    return number;
                }

                strcpy(entry->arguments, text);
            }
        } else if (!appendEntry(config, key, value)) {
            return number;
        }
    }

    int initial = *preferred ? findEntry(config, preferred) : 0;

    if (ferror(file) || !config->count || initial < 0) {
        return number + 1;
    }

    config->initial = initial;
    return 0;
}
