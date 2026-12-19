// SPDX-License-Identifier: MPL-2.0
#include "boot.h"
#include <devices/inputevent.h>
#include <graphics/gfxbase.h>
#include <intuition/intuitionbase.h>
#include <proto/dos.h>
#include <proto/exec.h>
#include <proto/graphics.h>
#include <proto/intuition.h>
#include <stdlib.h>
#include <string.h>

struct IntuitionBase* IntuitionBase;
struct GfxBase* GfxBase;

static const char version[] __attribute__((used)) = VERSION_STRING;
enum { KEY_ENTER = 0x43, KEY_RETURN, KEY_ESCAPE, KEY_UP = 0x4c, KEY_DOWN };

struct BootMenu {
    struct Window* window;
    WORD left, right, top, height;
    const struct Config* config;
    unsigned selected, first, rows;
    ULONG start, micros;
    LONG remaining;
};

static void label(struct BootMenu* menu, WORD x, WORD y, WORD right, const char* text)
{
    struct RastPort* rp = menu->window->RPort;
    struct TextExtent extent;
    ULONG length = TextFit(rp, text, strlen(text), &extent, NULL, 1, right - x + 1, rp->TxHeight);

    Move(rp, x, y + rp->TxBaseline);
    Text(rp, text, length);
}

static void draw(struct BootMenu* menu)
{
    struct RastPort* rp = menu->window->RPort;
    WORD left = menu->left, right = menu->right, top = menu->top, height = menu->height;

    if (menu->first > menu->selected) {
        menu->first = menu->selected;
    } else if (menu->selected >= menu->first + menu->rows) {
        menu->first = menu->selected - menu->rows + 1;
    }

    SetDrMd(rp, JAM1);
    SetAPen(rp, 1);
    label(menu, left, top - 2 * height, right, "Emu68");
    Move(rp, left - 3, top - 3);
    Draw(rp, right + 3, top - 3);
    Draw(rp, right + 3, top + menu->rows * height + 2);
    Draw(rp, left - 3, top + menu->rows * height + 2);
    Draw(rp, left - 3, top - 3);

    for (unsigned row = 0; row < menu->rows; ++row) {
        unsigned i = menu->first + row;
        WORD y = top + row * height;
        BOOL active = menu->selected == i;

        SetAPen(rp, active ? 1 : 0);
        RectFill(rp, left, y, right, y + height - 1);
        SetAPen(rp, active ? 0 : 1);
        const struct Entry* entry = &menu->config->entries[i];
        WORD textY = y + (height - rp->TxHeight) / 2;
        WORD x = left + rp->TxWidth;
        WORD deviceX = right - rp->TxWidth - TextLength(rp, entry->device, strlen(entry->device));

        if (deviceX > x + 2 * rp->TxWidth) {
            label(menu, x, textY, deviceX - rp->TxWidth, entry->label);
        } else {
            deviceX = x;
        }

        label(menu, deviceX, textY, right, entry->device);
    }

    SetAPen(rp, 1);
    label(menu, left, top + (menu->rows + 1) * height, right, "Up/Down, Return or click");
}

static void drawTimeout(struct BootMenu* menu)
{
    struct RastPort* rp = menu->window->RPort;
    WORD y = menu->top + (menu->rows + 2) * menu->height;

    SetAPen(rp, 0);
    RectFill(rp, menu->left, y, menu->right, y + menu->height - 1);

    if (menu->remaining > 0) {
        char text[48];

        snprintf(text, sizeof(text), "Default in %ld s", menu->remaining);

        SetAPen(rp, 1);
        label(menu, menu->left, y, menu->right, text);
    }
}

static LONG choose(struct Window* window, const struct Config* config)
{
    struct RastPort* rp = window->RPort;
    WORD height = rp->TxHeight * 2;
    WORD margin = window->Width / 10;
    LONG timeout = config->timeout;
    int capacity = window->Height / height - 6;

    if (capacity < 1) {
        return -1;
    }

    unsigned rows = config->count < (unsigned)capacity ? config->count : (unsigned)capacity;
    struct BootMenu menu = {
        .window = window,
        .left = margin,
        .right = window->Width - margin - 1,
        .top = (window->Height - rows * height) / 2,
        .height = height,
        .config = config,
        .rows = rows,
        .selected = config->initial,
        .remaining = timeout,
    };

    draw(&menu);
    drawTimeout(&menu);
    ScreenToFront(window->WScreen);
    ActivateWindow(window);
    CurrentTime(&menu.start, &menu.micros);

    for (;;) {
        WaitPort(window->UserPort);
        struct IntuiMessage* message;

        while ((message = (struct IntuiMessage*)GetMsg(window->UserPort))) {
            ULONG event = message->Class;
            UWORD code = message->Code;
            WORD x = message->MouseX, y = message->MouseY;
            LONG elapsed = (LONG)(message->Seconds - menu.start) - (message->Micros < menu.micros);

            ReplyMsg((struct Message*)message);

            if (event == IDCMP_INTUITICKS && menu.remaining > 0 && elapsed >= 0) {
                if (elapsed >= timeout) {
                    return menu.selected;
                }

                if (menu.remaining != timeout - elapsed) {
                    menu.remaining = timeout - elapsed;
                    drawTimeout(&menu);
                }
            } else if (event == IDCMP_MOUSEBUTTONS && code == SELECTDOWN && x >= menu.left && x <= menu.right &&
                y >= menu.top && y < menu.top + (WORD)rows * height) {
                return menu.first + (y - menu.top) / height;
            } else if (event == IDCMP_RAWKEY && !(code & IECODE_UP_PREFIX)) {
                if (code == KEY_RETURN || code == KEY_ENTER) {
                    return menu.selected;
                }

                if (code == KEY_ESCAPE) {
                    return -1;
                }

                if (code == KEY_UP || code == KEY_DOWN) {
                    if (code == KEY_UP && menu.selected) {
                        --menu.selected;
                    } else if (code == KEY_DOWN && menu.selected + 1 < config->count) {
                        ++menu.selected;
                    }

                    menu.remaining = 0;
                    drawTimeout(&menu);
                    draw(&menu);
                }
            }
        }
    }
}

static LONG selectDisk(const struct Config* config)
{
    IntuitionBase = (struct IntuitionBase*)OpenLibrary("intuition.library", 37);
    GfxBase = (struct GfxBase*)OpenLibrary("graphics.library", 37);
    LONG choice = -1;

    if (IntuitionBase && GfxBase) {
        struct ColorSpec colors[] = {{0, 0, 0, 0}, {1, 15, 15, 15}, {-1, 0, 0, 0}};
        struct Screen* screen = OpenScreenTags(NULL, SA_Type, CUSTOMSCREEN, SA_Depth, 1, SA_Quiet, TRUE, SA_Behind,
            TRUE, SA_ShowTitle, FALSE, SA_Draggable, FALSE, SA_Colors, (ULONG)colors, TAG_DONE);

        if (screen) {
            ULONG flags = WFLG_BORDERLESS | WFLG_BACKDROP | WFLG_RMBTRAP | WFLG_SIMPLE_REFRESH | WFLG_NOCAREREFRESH;
            ULONG mask = IDCMP_RAWKEY | IDCMP_MOUSEBUTTONS | IDCMP_INTUITICKS;
            struct Window* window = OpenWindowTags(NULL, WA_CustomScreen, (ULONG)screen, WA_Width, screen->Width,
                WA_Height, screen->Height, WA_Flags, flags, WA_IDCMP, mask, TAG_DONE);

            if (window) {
                choice = choose(window, config);
                CloseWindow(window);
            }

            CloseScreen(screen);
        }
    }

    if (GfxBase) {
        CloseLibrary((struct Library*)GfxBase);
    }

    if (IntuitionBase) {
        CloseLibrary((struct Library*)IntuitionBase);
    }

    return choice;
}

int main(void)
{
    const char* path = "S:Emu68BootMenu.conf";
    FILE* file = fopen(path, "r");

    if (!file) {
        PrintFault(IoErr(), path);
        return RETURN_FAIL;
    }

    struct Config config;
    int error = readConfig(file, &config);
    fclose(file);

    if (error) {
        printf("Invalid configuration in %s at line %d\n", path, error);
        free(config.entries);
        return RETURN_FAIL;
    }

    discoverDisks(&config);

    LONG choice = selectDisk(&config);
    LONG result = choice < 0 ? RETURN_WARN : bootDevice(&config.entries[choice]);

    free(config.entries);
    return result;
}
