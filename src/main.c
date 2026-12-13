// SPDX-License-Identifier: MPL-2.0
#include <devices/inputevent.h>
#include <graphics/gfxbase.h>
#include <intuition/intuitionbase.h>
#include <proto/exec.h>
#include <proto/graphics.h>
#include <proto/intuition.h>
#include <stdio.h>
#include <string.h>

struct IntuitionBase* IntuitionBase;
struct GfxBase* GfxBase;

static const char version[] __attribute__((used)) = VERSION_STRING;
static const char* const entries[] = {"AmigaOS 3.2.3", "AmigaOS 4.1 Final Edition"};
enum { CLASSIC, POWERPC, COUNTDOWN = 10 };
enum { KEY_ENTER = 0x43, KEY_RETURN, KEY_ESCAPE, KEY_UP = 0x4c, KEY_DOWN };

struct BootMenu {
    struct Window* window;
    WORD left, right, top, height;
    UWORD selected;
    ULONG start, micros;
    LONG remaining;
};

static void label(struct RastPort* rp, WORD x, WORD y, const char* text)
{
    Move(rp, x, y + rp->TxBaseline);
    Text(rp, text, strlen(text));
}

static void draw(struct BootMenu* menu)
{
    struct RastPort* rp = menu->window->RPort;
    WORD left = menu->left, right = menu->right, top = menu->top, height = menu->height;

    SetDrMd(rp, JAM1);
    SetAPen(rp, 1);
    label(rp, left, top - 2 * height, "Emu68");
    Move(rp, left - 3, top - 3);
    Draw(rp, right + 3, top - 3);
    Draw(rp, right + 3, top + 2 * height + 2);
    Draw(rp, left - 3, top + 2 * height + 2);
    Draw(rp, left - 3, top - 3);

    for (UWORD i = CLASSIC; i <= POWERPC; ++i) {
        WORD y = top + i * height;
        BOOL active = menu->selected == i;

        SetAPen(rp, active ? 1 : 0);
        RectFill(rp, left, y, right, y + height - 1);
        SetAPen(rp, active ? 0 : 1);
        label(rp, left + rp->TxWidth, y + (height - rp->TxHeight) / 2, entries[i]);
    }

    SetAPen(rp, 1);
    label(rp, left, top + 3 * height, "Up/Down and Return, or click");
}

static void drawTimeout(struct BootMenu* menu)
{
    struct RastPort* rp = menu->window->RPort;
    WORD y = menu->top + 4 * menu->height;

    SetAPen(rp, 0);
    RectFill(rp, menu->left, y, menu->right, y + menu->height - 1);

    if (menu->remaining > 0) {
        char text[48];

        snprintf(text, sizeof(text), "Default in %ld s", menu->remaining);

        SetAPen(rp, 1);
        label(rp, menu->left, y, text);
    }
}

static UWORD choose(struct Window* window)
{
    struct RastPort* rp = window->RPort;
    WORD height = rp->TxHeight * 2;
    WORD margin = window->Width / 10;
    struct BootMenu menu = {
        .window = window,
        .left = margin,
        .right = window->Width - margin - 1,
        .top = window->Height / 2 - height,
        .height = height,
        .selected = CLASSIC,
        .remaining = COUNTDOWN,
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
                if (elapsed >= COUNTDOWN) {
                    return CLASSIC;
                }

                if (menu.remaining != COUNTDOWN - elapsed) {
                    menu.remaining = COUNTDOWN - elapsed;
                    drawTimeout(&menu);
                }
            } else if (event == IDCMP_MOUSEBUTTONS && code == SELECTDOWN && x >= menu.left && x <= menu.right &&
                y >= menu.top && y < menu.top + 2 * height) {
                return (y - menu.top) / height;
            } else if (event == IDCMP_RAWKEY && !(code & IECODE_UP_PREFIX)) {
                if (code == KEY_RETURN || code == KEY_ENTER) {
                    return menu.selected;
                }

                if (code == KEY_ESCAPE) {
                    return CLASSIC;
                }

                if (code == KEY_UP || code == KEY_DOWN) {
                    menu.selected = code == KEY_UP ? CLASSIC : POWERPC;
                    menu.remaining = 0;
                    drawTimeout(&menu);
                    draw(&menu);
                }
            }
        }
    }
}

int main(void)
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
                choice = choose(window);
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

    if (choice < 0) {
        return 20;
    }

    // Keep the boot policy in the caller. AmigaDOS can capture this with Set.
    puts(choice == POWERPC ? "4" : "3");
    return 0;
}
