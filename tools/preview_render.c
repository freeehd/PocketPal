// Host-side screen compositor: drives the project's real u8g2 with a null
// transport and dumps the 128x64 framebuffer as PGM, so UI changes can be looked
// at instead of asserted. Mirrors the draw order in src/main.cpp.
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include "u8g2.h"
#include "pose_data.h"

static uint8_t byte_nop(u8x8_t *u8x8, uint8_t msg, uint8_t arg_int, void *arg_ptr) {
    (void)u8x8; (void)arg_int; (void)arg_ptr;
    if (msg == U8X8_MSG_BYTE_INIT || msg == U8X8_MSG_BYTE_START_TRANSFER ||
        msg == U8X8_MSG_BYTE_END_TRANSFER || msg == U8X8_MSG_BYTE_SET_DC) return 1;
    return 1;
}
static u8g2_t u8g2;

static void dumpscreen(const char *name) {
    char path[64];
    snprintf(path, sizeof path, "%s.pgm", name);
    FILE *f = fopen(path, "wb");
    const uint8_t *b = u8g2_GetBufferPtr(&u8g2);
    fprintf(f, "P5\n128 64\n255\n");
    for (int y = 0; y < 64; y++)
        for (int x = 0; x < 128; x++) {
            const int on = (b[(y / 8) * 128 + x] >> (y % 8)) & 1;
            fputc(on ? 255 : 0, f);
        }
    fclose(f);
    printf("%s\n", path);
}

static void sprite(int x, int y) {
    for (int r = 0; r < 40; r++)
        for (int c = 0; c < 40; c++)
            if (POSE_IDLE[r][c] == 49) u8g2_DrawPixel(&u8g2, x + c, y + r);
}

static void home(void) {
    u8g2_ClearBuffer(&u8g2);
    u8g2_SetFont(&u8g2, u8g2_font_5x7_tr);
    u8g2_DrawFrame(&u8g2, 6, 13, 22, 20);
    u8g2_DrawVLine(&u8g2, 17, 13, 20);
    u8g2_DrawFrame(&u8g2, 30, 34, 6, 6);
    u8g2_DrawHLine(&u8g2, 0, 53, 128);
    sprite(44, 14);
    u8g2_DrawStr(&u8g2, 0, 7, "pocketpal");
    u8g2_DrawStr(&u8g2, 126 - u8g2_GetStrWidth(&u8g2, "09:41"), 7, "09:41");
    u8g2_DrawStr(&u8g2, 96, 7, "12c");
    u8g2_DrawPixel(&u8g2, 92, 3);
    u8g2_DrawHLine(&u8g2, 0, 54, 128);
    u8g2_DrawStr(&u8g2, 2, 62, "3/6");
    u8g2_DrawFrame(&u8g2, 24, 57, 14, 4);
    u8g2_DrawBox(&u8g2, 25, 58, 6, 2);
    u8g2_DrawStr(&u8g2, 42, 62, "> feed the cat");
    dumpscreen("preview-home");
}

static void today(void) {
    u8g2_ClearBuffer(&u8g2);
    u8g2_SetFont(&u8g2, u8g2_font_5x7_tr);
    u8g2_DrawStr(&u8g2, 2, 7, "today");
    u8g2_DrawStr(&u8g2, 126 - u8g2_GetStrWidth(&u8g2, "2/4"), 7, "2/4");
    u8g2_DrawHLine(&u8g2, 0, 9, 128);

    const char *marks[3] = {"[x]", "[ ]", "[ ]"};
    const char *titles[3] = {"water the plants", "read 20 pages", "call mum"};
    const char *rights[3] = {"done", "20m", ""};
    for (int i = 0; i < 3; i++) {
        const int y = 11 + i * 11;
        const int inv = (i == 0);
        if (inv) u8g2_DrawBox(&u8g2, 0, y, 128, 11);
        u8g2_SetDrawColor(&u8g2, inv ? 0 : 1);
        u8g2_DrawStr(&u8g2, 4, y + 8, marks[i]);
        u8g2_DrawStr(&u8g2, 24, y + 8, titles[i]);
        if (rights[i][0])
            u8g2_DrawStr(&u8g2, 124 - u8g2_GetStrWidth(&u8g2, rights[i]), y + 8, rights[i]);
        u8g2_SetDrawColor(&u8g2, 1);
    }
    u8g2_DrawHLine(&u8g2, 0, 54, 128);
    u8g2_DrawStr(&u8g2, 2, 62, "hold back");
    u8g2_DrawStr(&u8g2, 126 - u8g2_GetStrWidth(&u8g2, "2x ok"), 62, "2x ok");
    dumpscreen("preview-today");
}

static void focus(void) {
    u8g2_ClearBuffer(&u8g2);
    u8g2_SetFont(&u8g2, u8g2_font_5x7_tr);
    u8g2_DrawStr(&u8g2, 2, 7, "focus together");
    u8g2_DrawStr(&u8g2, 126 - u8g2_GetStrWidth(&u8g2, "09:41"), 7, "09:41");
    u8g2_DrawHLine(&u8g2, 0, 9, 128);
    u8g2_SetFont(&u8g2, u8g2_font_10x20_tr);
    u8g2_DrawStr(&u8g2, 2, 32, "25:00");
    u8g2_SetFont(&u8g2, u8g2_font_5x7_tr);
    u8g2_DrawStr(&u8g2, 2, 43, "reading together");
    u8g2_DrawFrame(&u8g2, 2, 46, 76, 6);
    u8g2_DrawBox(&u8g2, 4, 48, 18, 2);
    sprite(86, 13);
    u8g2_DrawHLine(&u8g2, 0, 55, 128);
    u8g2_DrawStr(&u8g2, 2, 63, "hold pause");
    u8g2_DrawStr(&u8g2, 126 - u8g2_GetStrWidth(&u8g2, "2x menu"), 63, "2x menu");
    dumpscreen("preview-focus");
}

static void todayUpper(void) {
    u8g2_ClearBuffer(&u8g2);
    u8g2_SetFont(&u8g2, u8g2_font_5x7_tr);
    u8g2_DrawStr(&u8g2, 2, 7, "TODAY");
    u8g2_DrawStr(&u8g2, 126 - u8g2_GetStrWidth(&u8g2, "2/4"), 7, "2/4");
    u8g2_DrawHLine(&u8g2, 0, 9, 128);
    const char *marks[3] = {"[X]", "[ ]", "[ ]"};
    const char *titles[3] = {"WATER THE PLANTS", "READ 20 PAGES", "CALL MUM"};
    const char *rights[3] = {"DONE", "20M", ""};
    for (int i = 0; i < 3; i++) {
        const int y = 11 + i * 11;
        const int inv = (i == 0);
        if (inv) u8g2_DrawBox(&u8g2, 0, y, 128, 11);
        u8g2_SetDrawColor(&u8g2, inv ? 0 : 1);
        u8g2_DrawStr(&u8g2, 4, y + 8, marks[i]);
        u8g2_DrawStr(&u8g2, 24, y + 8, titles[i]);
        if (rights[i][0]) u8g2_DrawStr(&u8g2, 124 - u8g2_GetStrWidth(&u8g2, rights[i]), y + 8, rights[i]);
        u8g2_SetDrawColor(&u8g2, 1);
    }
    u8g2_DrawHLine(&u8g2, 0, 54, 128);
    u8g2_DrawStr(&u8g2, 2, 62, "HOLD BACK");
    u8g2_DrawStr(&u8g2, 126 - u8g2_GetStrWidth(&u8g2, "2X OK"), 62, "2X OK");
    dumpscreen("preview-today-upper");
}

int main(void) {
    u8g2_Setup_sh1106_128x64_noname_f(&u8g2, U8G2_R0, byte_nop, u8x8_dummy_cb);
    u8g2_InitDisplay(&u8g2);
    u8g2_SetPowerSave(&u8g2, 0);
    home(); today(); focus(); todayUpper();
    return 0;
}