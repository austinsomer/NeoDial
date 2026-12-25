#include "neodial/palette.h"

#include <stdbool.h>

#include "core/resident.h"

ECHO_RESIDENT static const Palette PALETTES[PALETTE_COUNT] =
    {
        [PALETTE_PAPER] =
            {
                .bg = COLOR_RGB(0xEC, 0xE8, 0xDF),
                .ink = COLOR_RGB(0x1C, 0x1B, 0x19),
                .mute = COLOR_RGB(0x66, 0x61, 0x5A),
                .key = COLOR_RGB(0x3D, 0x3A, 0x35),
                .faint = COLOR_RGB(0xCB, 0xC5, 0xB8),
                .acc = COLOR_RGB(0xE4, 0x57, 0x2E),
                .sel_bg = COLOR_RGB(0x1C, 0x1B, 0x19),
                .sel_ink = COLOR_RGB(0xEC, 0xE8, 0xDF),
                .sel_mute = COLOR_RGB(0xB9, 0xB3, 0xA7),
            },
        [PALETTE_INK] =
            {
                .bg = COLOR_RGB(0x15, 0x14, 0x12),
                .ink = COLOR_RGB(0xEC, 0xE8, 0xDF),
                .mute = COLOR_RGB(0x95, 0x8F, 0x84),
                .key = COLOR_RGB(0xC2, 0xBD, 0xB3),
                .faint = COLOR_RGB(0x38, 0x35, 0x2F),
                .acc = COLOR_RGB(0xF0, 0x64, 0x3A),
                .sel_bg = COLOR_RGB(0xEC, 0xE8, 0xDF),
                .sel_ink = COLOR_RGB(0x15, 0x14, 0x12),
                .sel_mute = COLOR_RGB(0x5E, 0x59, 0x4F),
            },
        [PALETTE_HIFI] =
            {
                .bg = COLOR_RGB(0x04, 0x0A, 0x0B),
                .ink = COLOR_RGB(0x8F, 0xFB, 0xE8),
                .mute = COLOR_RGB(0x4F, 0xD0, 0xBD),
                .key = COLOR_RGB(0x8F, 0xFB, 0xE8),
                .faint = COLOR_RGB(0x11, 0x38, 0x35),
                .acc = COLOR_RGB(0xFF, 0x5A, 0x3C),
                .sel_bg = COLOR_RGB(0x0D, 0x4A, 0x47),
                .sel_ink = COLOR_RGB(0xD6, 0xFF, 0xF8),
                .sel_mute = COLOR_RGB(0x7F, 0xD9, 0xCB),
                .meter = COLOR_RGB(0x3F, 0xE3, 0xCB),
            },
        [PALETTE_OMARCHY] =
            {
                .bg = COLOR_RGB(0x11, 0x1C, 0x18),
                .ink = COLOR_RGB(0xC1, 0xC4, 0x97),
                .mute = COLOR_RGB(0x81, 0xB8, 0xA8),
                .key = COLOR_RGB(0xC1, 0xC4, 0x97),
                .faint = COLOR_RGB(0x2B, 0x4A, 0x3E),
                .acc = COLOR_RGB(0x2D, 0xD5, 0xB7),
                .sel_bg = COLOR_RGB(0x2B, 0x4A, 0x3E),
                .sel_ink = COLOR_RGB(0xF7, 0xF0, 0xC2),
                .sel_mute = COLOR_RGB(0x81, 0xB8, 0xA8),
            },
        [PALETTE_SMOKE] =
            {
                .bg = COLOR_RGB(0x15, 0x17, 0x1C),
                .ink = COLOR_RGB(0xF3, 0xF5, 0xFA),
                .mute = COLOR_RGB(0xA9, 0xB0, 0xC0),
                .key = COLOR_RGB(0xC0, 0xC6, 0xD4),
                .faint = COLOR_RGB(0x34, 0x38, 0x43),
                .acc = COLOR_RGB(0x9F, 0xC4, 0xFF),
                .sel_bg = COLOR_RGB(0x3A, 0x3F, 0x4B),
                .sel_ink = COLOR_RGB(0xFF, 0xFF, 0xFF),
                .sel_mute = COLOR_RGB(0xB4, 0xBA, 0xC8),
            },
        [PALETTE_WHEEL] =
            {
                .bg = COLOR_RGB(0x11, 0x12, 0x14),
                .ink = COLOR_RGB(0xF2, 0xF2, 0xF4),
                .mute = COLOR_RGB(0xA9, 0xAD, 0xB5),
                .key = COLOR_RGB(0xD6, 0xD9, 0xDE),
                .faint = COLOR_RGB(0x34, 0x36, 0x3B),
                .acc = COLOR_RGB(0x5F, 0xB0, 0xF5),
                .sel_bg = COLOR_RGB(0x1F, 0x6F, 0xCC),
                .sel_ink = COLOR_RGB(0xFF, 0xFF, 0xFF),
                .sel_mute = COLOR_RGB(0xCF, 0xE3, 0xFA),
            },
        [PALETTE_DUSK] =
            {
                .bg = COLOR_RGB(0x2A, 0x20, 0x38),
                .ink = COLOR_RGB(0xFF, 0xFF, 0xFF),
                .mute = COLOR_RGB(0xC9, 0xB4, 0xC8),
                .key = COLOR_RGB(0xE6, 0xD9, 0xE4),
                .faint = COLOR_RGB(0x4C, 0x3A, 0x56),
                .acc = COLOR_RGB(0xE5, 0xA0, 0x0D),
                .sel_bg = COLOR_RGB(0xE5, 0xA0, 0x0D),
                .sel_ink = COLOR_RGB(0x1A, 0x12, 0x06),
                .sel_mute = COLOR_RGB(0x5A, 0x43, 0x0C),
            },
        [PALETTE_POCKET] =
            {
                .bg = COLOR_RGB(0xE9, 0xE8, 0xE4),
                .ink = COLOR_RGB(0x1D, 0x1D, 0x1B),
                .mute = COLOR_RGB(0x5D, 0x5C, 0x58),
                .key = COLOR_RGB(0x3A, 0x3A, 0x37),
                .faint = COLOR_RGB(0xCF, 0xCD, 0xC7),
                .acc = COLOR_RGB(0xFB, 0x5B, 0x1C),
                .sel_bg = COLOR_RGB(0x1D, 0x1D, 0x1B),
                .sel_ink = COLOR_RGB(0xFF, 0xFF, 0xFF),
                .sel_mute = COLOR_RGB(0xB9, 0xB7, 0xB0),
            },
        [PALETTE_MIXTAPE] =
            {
                .bg = COLOR_RGB(0x2B, 0x1A, 0x4A),
                .ink = COLOR_RGB(0xFF, 0xFF, 0xFF),
                .mute = COLOR_RGB(0xD9, 0xC4, 0xE6),
                .key = COLOR_RGB(0xFF, 0xD6, 0xC2),
                .faint = COLOR_RGB(0x5A, 0x43, 0x80),
                .acc = COLOR_RGB(0xFF, 0xC5, 0x1F),
                .sel_bg = COLOR_RGB(0xC2, 0x2F, 0x49),
                .sel_ink = COLOR_RGB(0xFF, 0xFF, 0xFF),
                .sel_mute = COLOR_RGB(0xFF, 0xDB, 0xE0),
            },
        [PALETTE_ONE_BIT] =
            {
                .bg = COLOR_RGB(0xFF, 0xFF, 0xFF),
                .ink = COLOR_RGB(0x00, 0x00, 0x00),
                .mute = COLOR_RGB(0x00, 0x00, 0x00),
                .key = COLOR_RGB(0x00, 0x00, 0x00),
                .faint = COLOR_RGB(0xC8, 0xC8, 0xC8),
                .acc = COLOR_RGB(0x00, 0x00, 0x00),
                .sel_bg = COLOR_RGB(0x00, 0x00, 0x00),
                .sel_ink = COLOR_RGB(0xFF, 0xFF, 0xFF),
                .sel_mute = COLOR_RGB(0xFF, 0xFF, 0xFF),
            },
};

static const char *const NAMES[PALETTE_COUNT] = {
    [PALETTE_PAPER] = "Paper",         [PALETTE_INK] = "Ink",
    [PALETTE_AUTO] = "Auto",           [PALETTE_HIFI] = "Hi-fi",
    [PALETTE_OMARCHY] = "Omarchy",     [PALETTE_SMOKE] = "Smoke",
    [PALETTE_WHEEL] = "Click wheel",   [PALETTE_DUSK] = "Dusk",
    [PALETTE_POCKET] = "Pocket radio", [PALETTE_MIXTAPE] = "Mixtape",
    [PALETTE_ONE_BIT] = "One bit",
};

const Palette *palette_of(PaletteKind kind)
{
    bool known = (unsigned)kind < PALETTE_COUNT && kind != PALETTE_AUTO;
    return &PALETTES[known ? kind : PALETTE_PAPER];
}

const char *palette_name(PaletteKind kind)
{
    return (unsigned)kind < PALETTE_COUNT ? NAMES[kind] : "";
}

PaletteKind palette_for_hour(PaletteKind choice, int hour)
{
    if (choice != PALETTE_AUTO) {
        return choice;
    }
    bool night = hour >= PALETTE_NIGHT_FROM || (hour >= 0 && hour < PALETTE_NIGHT_UNTIL);
    return night ? PALETTE_INK : PALETTE_PAPER;
}
