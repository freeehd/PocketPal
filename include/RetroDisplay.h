#pragma once

#include <Arduino.h>
#include <SPI.h>
#include <U8g2lib.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7735.h>
#include <cstring>
#include <math.h>
#include "SpriteArt.h"

#ifndef POCKETPAL_TFT_CS
#define POCKETPAL_TFT_CS 7
#endif
#ifndef POCKETPAL_TFT_DC
#define POCKETPAL_TFT_DC 2
#endif
#ifndef POCKETPAL_TFT_RST
#define POCKETPAL_TFT_RST 3
#endif
#ifndef POCKETPAL_TFT_SCK
#define POCKETPAL_TFT_SCK 4
#endif
#ifndef POCKETPAL_TFT_MOSI
#define POCKETPAL_TFT_MOSI 6
#endif
#ifndef POCKETPAL_TFT_TAB
#define POCKETPAL_TFT_TAB INITR_BLACKTAB
#endif
#ifndef POCKETPAL_TFT_ROTATION
#define POCKETPAL_TFT_ROTATION 1
#endif
#ifndef POCKETPAL_TFT_SPI_HZ
#define POCKETPAL_TFT_SPI_HZ 40000000UL
#endif
#ifndef POCKETPAL_TFT_BGR
#define POCKETPAL_TFT_BGR 0
#endif

static constexpr int TFT_W = 160;
static constexpr int TFT_H = 128;
static_assert(POCKETPAL_TFT_SPI_HZ >= 1000000UL && POCKETPAL_TFT_SPI_HZ <= 80000000UL, "Invalid TFT SPI clock");

namespace pocketpal {

// 32-color Cozy Retro Handheld Palette (16-bit Tamagotchi Pix / GBA / Stardew warmth).
namespace Pal {
    enum Index : uint8_t {
        Paper      = 0,  // #F7ECDA warm handheld parchment canvas
        Ink        = 1,  // #382119 crisp dark espresso pixel outline & ink
        Fur        = 2,  // #FFF8EE rabbit soft cream fur & bright specular glint
        Blush      = 3,  // #EE8C96 rabbit rosy inner ears, cheeks & hearts
        Biscuit    = 4,  // #E5C1A0 rabbit paw shade, warm bevel & sand
        Muted      = 5,  // #7A5D50 secondary cocoa text & subtle seams
        Line       = 6,  // #D2B99E recessed border & shadow tone
        Card       = 7,  // #FFFDF7 elevated cartridge / card face
        SoftCard   = 8,  // #EADAC3 handheld shell header/footer & recessed trough
        WallDay    = 9,  // #F2E2CE daytime cottage wallpaper stripe A
        FloorDay   = 10, // #C99D7C daytime warm oak floor
        PlankDay   = 11, // #A87B5B oak plank joints, wainscot & rug shadow
        TrimDay    = 12, // #6E4A3E rich chestnut wood molding & furniture frame
        SkyDay     = 13, // #AEDCE8 sunny window sky blue
        SunGold    = 14, // #F6C64E golden sun, coins, trophy, lamp glow & stars
        Leaf       = 15, // #688B52 sage foliage, completed checks & healthy gauge
        LeafLight  = 16, // #9AC07A bright sprout highlight & sunlit meadow
        LeafDark   = 17, // #43633D deep forest pine & plant stems
        Rose       = 18, // #D4707C braided rug, curtains, tufted bed & HP bar
        RoseSoft   = 19, // #F7D8DC soft rose valance, alert tint & highlight
        Terracotta = 20, // #C6735B clay plant pot, satchel & brick book
        Carrot     = 21, // #EC8539 plump carrot, focus accent & active tab
        WallNight  = 22, // #5E5670 twilight cottage wallpaper
        FloorNight = 23, // #746270 twilight oak floor
        TrimNight  = 24, // #3B3148 twilight wood molding & header
        SkyNight   = 25, // #2E3859 midnight starry sky & deep sea
        MoonGlow   = 26, // #FFF1A8 crescent moon, fireflies & lamp core
        Water      = 27, // #4F93B0 crystal lake water, rain & EN bar
        WaterSoft  = 28, // #CBE5EC aquarium water, cloud & wave foam
        WaterDeep  = 29, // #2F627D deep lake shadow & wi-fi badge
        Berry      = 30, // #875690 8-bit synth, sleepy zZ & rare moon koi
        RedAlert   = 31, // #C94444 urgent due badge, bobber & low-stat alert
        Count      = 32
    };

    static constexpr uint32_t kRgb24[Count] = {
        0xF7ECDA, 0x382119, 0xFFF8EE, 0xEE8C96, 0xE5C1A0, 0x7A5D50, 0xD2B99E, 0xFFFDF7,
        0xEADAC3, 0xF2E2CE, 0xC99D7C, 0xA87B5B, 0x6E4A3E, 0xAEDCE8, 0xF6C64E, 0x688B52,
        0x9AC07A, 0x43633D, 0xD4707C, 0xF7D8DC, 0xC6735B, 0xEC8539, 0x5E5670, 0x746270,
        0x3B3148, 0x2E3859, 0xFFF1A8, 0x4F93B0, 0xCBE5EC, 0x2F627D, 0x875690, 0xC94444
    };
}

} // namespace pocketpal

static Adafruit_ST7735 tft(&SPI, POCKETPAL_TFT_CS, POCKETPAL_TFT_DC, POCKETPAL_TFT_RST);

// 20 KB native 160x128 indexed color canvas + 20 KB shadow buffer for 64-bit dirty-rect diffing.
alignas(4) static uint8_t colorBuf[128][160];
alignas(4) static uint8_t previousBuffer[128][160];
alignas(4) static uint16_t palBE[pocketpal::Pal::Count];
alignas(4) static uint16_t tftChunkBuf[160 * 16];

static bool displaySynced = false;
static uint32_t displayFrames = 0, displayTransfers = 0, displaySkipped = 0;
static uint32_t displayMicros = 0, displayPeak = 0, displayRects = 0, displayPixels = 0;
static uint8_t tftBrightPct = 92;

static inline uint16_t bswap16_(uint16_t v) { return uint16_t((v << 8) | (v >> 8)); }

static inline uint16_t pack565BE_(uint32_t r8, uint32_t g8, uint32_t b8) {
    #if POCKETPAL_TFT_BGR
    const uint32_t tmp = r8; r8 = b8; b8 = tmp;
    #endif
    const uint16_t v = uint16_t(((r8 & 0xF8u) << 8) | ((g8 & 0xFCu) << 3) | (b8 >> 3));
    return bswap16_(v);
}

static inline void rebuildTftLut() {
    for (unsigned i = 0; i < pocketpal::Pal::Count; ++i) {
        const uint32_t hex = pocketpal::Pal::kRgb24[i];
        const uint8_t r = uint8_t((((hex >> 16) & 0xFFu) * tftBrightPct) / 100u);
        const uint8_t g = uint8_t((((hex >> 8)  & 0xFFu) * tftBrightPct) / 100u);
        const uint8_t b = uint8_t((( hex        & 0xFFu) * tftBrightPct) / 100u);
        palBE[i] = pack565BE_(r, g, b);
    }
}

static inline void tftBlitRect(uint8_t q0, uint8_t q1, uint8_t y0, uint8_t y1) {
    if (q0 > q1 || q1 >= 40 || y0 > y1 || y1 >= 128) return;
    const uint32_t qCount = uint32_t(q1 - q0 + 1u);
    const uint32_t dstX0 = q0 * 4u;
    const uint32_t dstW = qCount * 4u;
    const uint32_t dstY0 = uint32_t(y0);
    const uint32_t dstH = uint32_t(y1 - y0 + 1u);
    const uint32_t maxLinesPerChunk = (sizeof(tftChunkBuf) / sizeof(uint16_t)) / dstW;

    ++displayRects;
    displayPixels += dstW * dstH;

    tft.startWrite();
    tft.setAddrWindow(uint16_t(dstX0), uint16_t(dstY0), uint16_t(dstW), uint16_t(dstH));

    uint32_t chunkLines = 0;
    uint16_t* out = tftChunkBuf;
    for (uint32_t y = y0; y <= y1; ++y) {
        const uint8_t* src = &colorBuf[y][dstX0];
        for (uint32_t q = 0; q < qCount; ++q, src += 4, out += 4) {
            out[0] = palBE[src[0] & 31u];
            out[1] = palBE[src[1] & 31u];
            out[2] = palBE[src[2] & 31u];
            out[3] = palBE[src[3] & 31u];
        }
        if (++chunkLines >= maxLinesPerChunk) {
            SPI.writeBytes(reinterpret_cast<const uint8_t*>(tftChunkBuf), uint32_t((out - tftChunkBuf) * sizeof(uint16_t)));
            out = tftChunkBuf;
            chunkLines = 0;
        }
    }
    if (out > tftChunkBuf) {
        SPI.writeBytes(reinterpret_cast<const uint8_t*>(tftChunkBuf), uint32_t((out - tftChunkBuf) * sizeof(uint16_t)));
    }
    tft.endWrite();
}

static inline uint8_t nullU8x8Msg(u8x8_t*, uint8_t, uint8_t, void*) { return 1; }

class VirtualU8g2 : public U8G2 {
    bool contrastDirty = false;
    uint8_t fgCol = pocketpal::Pal::Ink;
    uint8_t bgCol = pocketpal::Pal::Paper;
    uint8_t drawMode = 1;

    uint8_t pen() const { return drawMode ? fgCol : bgCol; }

    static int cornerInset(int dy, int r) {
        if (r <= 0 || dy >= r) return 0;
        if (r == 1) return 1;
        if (r == 2) return dy == 0 ? 2 : 1;
        if (r == 3) return dy == 0 ? 3 : 1;
        const int d = r - 1 - dy;
        const int span = int(sqrtf(float(r * r - d * d)) + 0.5f);
        return r > span ? (r - span) : 0;
    }

    void clearScratchRect(int x0, int y0, int x1, int y1) {
        if (x0 < 0) x0 = 0; if (y0 < 0) y0 = 0;
        if (x1 > 159) x1 = 159; if (y1 > 127) y1 = 127;
        if (x0 > x1 || y0 > y1) return;
        uint8_t* sb = U8G2::getBufferPtr();
        const int p0 = y0 >> 3, p1 = y1 >> 3, w = x1 - x0 + 1;
        for (int p = p0; p <= p1; ++p) memset(sb + (p * 160) + x0, 0, size_t(w));
    }

    void stampScratchRect(int x0, int y0, int x1, int y1) {
        if (x0 < 0) x0 = 0; if (y0 < 0) y0 = 0;
        if (x1 > 159) x1 = 159; if (y1 > 127) y1 = 127;
        if (x0 > x1 || y0 > y1) return;
        const uint8_t* sb = U8G2::getBufferPtr();
        const uint8_t c = pen();
        const int p0 = y0 >> 3, p1 = y1 >> 3;
        for (int p = p0; p <= p1; ++p) {
            const uint8_t* row = sb + (p * 160);
            const int baseY = p << 3;
            for (int x = x0; x <= x1; ++x) {
                const uint8_t bits = row[x];
                if (!bits) continue;
                for (int b = 0; b < 8; ++b) {
                    if (bits & (1u << b)) {
                        const int yy = baseY + b;
                        if (yy >= y0 && yy <= y1) colorBuf[yy][x] = c;
                    }
                }
            }
        }
    }

public:
    VirtualU8g2() : U8G2() {
        u8g2_Setup_uc1638_160x128_f(getU8g2(), U8G2_R0, nullU8x8Msg, nullU8x8Msg);
    }
    void setBusClock(uint32_t) {}
    void begin() {
        rebuildTftLut();
        SPI.begin(POCKETPAL_TFT_SCK, -1, POCKETPAL_TFT_MOSI, POCKETPAL_TFT_CS);
        tft.initR(POCKETPAL_TFT_TAB);
        tft.setSPISpeed(POCKETPAL_TFT_SPI_HZ);
        tft.setRotation(POCKETPAL_TFT_ROTATION);
        tft.fillScreen(bswap16_(palBE[pocketpal::Pal::Paper]));
        initDisplay();
        U8G2::clearBuffer();
        U8G2::setDrawColor(1);
        clearBuffer();
    }

    void resetPen() { fgCol = pocketpal::Pal::Ink; bgCol = pocketpal::Pal::Paper; drawMode = 1; }
    void setColor(uint8_t c) { fgCol = c & 31u; drawMode = 1; }
    void setPen(uint8_t fg, uint8_t bg) { fgCol = fg & 31u; bgCol = bg & 31u; drawMode = 1; }
    void setDrawColor(uint8_t c) { drawMode = (c != 0) ? 1 : 0; }
    uint8_t activeColor() const { return pen(); }

    void clearBuffer(uint8_t fillCol = pocketpal::Pal::Paper) {
        memset(colorBuf, fillCol & 31u, sizeof(colorBuf));
        resetPen();
    }

    void drawPixel(int x, int y) {
        if (unsigned(x) < 160u && unsigned(y) < 128u) colorBuf[y][x] = pen();
    }
    void drawHLine(int x, int y, int w) {
        if (unsigned(y) >= 128u || w <= 0) return;
        int x1 = x + w - 1;
        if (x < 0) x = 0; if (x1 > 159) x1 = 159;
        if (x <= x1) memset(&colorBuf[y][x], pen(), size_t(x1 - x + 1));
    }
    void drawVLine(int x, int y, int h) {
        if (unsigned(x) >= 160u || h <= 0) return;
        int y1 = y + h - 1;
        if (y < 0) y = 0; if (y1 > 127) y1 = 127;
        const uint8_t c = pen();
        for (int yy = y; yy <= y1; ++yy) colorBuf[yy][x] = c;
    }
    void drawBox(int x, int y, int w, int h) {
        if (w <= 0 || h <= 0) return;
        int x1 = x + w - 1, y1 = y + h - 1;
        if (x < 0) x = 0; if (y < 0) y = 0;
        if (x1 > 159) x1 = 159; if (y1 > 127) y1 = 127;
        if (x > x1 || y > y1) return;
        const uint8_t c = pen();
        const size_t span = size_t(x1 - x + 1);
        for (int yy = y; yy <= y1; ++yy) memset(&colorBuf[yy][x], c, span);
    }
    void drawFrame(int x, int y, int w, int h) {
        if (w <= 0 || h <= 0) return;
        drawHLine(x, y, w);
        if (h > 1) drawHLine(x, y + h - 1, w);
        if (h > 2) { drawVLine(x, y + 1, h - 2); if (w > 1) drawVLine(x + w - 1, y + 1, h - 2); }
    }
    void drawRBox(int x, int y, int w, int h, int r) {
        if (w <= 0 || h <= 0) return;
        if (r * 2 > w) r = w / 2;
        if (r * 2 > h) r = h / 2;
        for (int dy = 0; dy < h; ++dy) {
            const int edge = dy < r ? dy : (h - 1 - dy < r ? h - 1 - dy : r);
            const int ins = cornerInset(edge, r);
            drawHLine(x + ins, y + dy, w - ins * 2);
        }
    }
    void drawRFrame(int x, int y, int w, int h, int r) {
        if (w <= 0 || h <= 0) return;
        if (r <= 0) { drawFrame(x, y, w, h); return; }
        if (r * 2 > w) r = w / 2;
        if (r * 2 > h) r = h / 2;
        for (int dy = 0; dy < h; ++dy) {
            const int edge = dy < r ? dy : (h - 1 - dy < r ? h - 1 - dy : r);
            const int ins = cornerInset(edge, r);
            if (dy == 0 || dy == h - 1) {
                drawHLine(x + ins, y + dy, w - ins * 2);
            } else {
                const int adjDy = (dy <= h / 2) ? (dy - 1) : (dy + 1);
                const int adjEdge = adjDy < r ? adjDy : (h - 1 - adjDy < r ? h - 1 - adjDy : r);
                const int adjIns = cornerInset(adjEdge, r);
                const int thick = (adjIns > ins + 1) ? (adjIns - ins) : 1;
                drawHLine(x + ins, y + dy, thick);
                drawHLine(x + w - ins - thick, y + dy, thick);
            }
        }
    }

    void drawStr(int x, int y, const char* s) {
        if (!s || !s[0]) return;
        const int w = U8G2::getStrWidth(s);
        const int x0 = x - 2, y0 = y - 28, x1 = x + w + 2, y1 = y + 6;
        clearScratchRect(x0, y0, x1, y1);
        U8G2::setDrawColor(1);
        U8G2::drawStr(x, y, s);
        stampScratchRect(x0, y0, x1, y1);
    }
    void drawCircle(int x, int y, int r) {
        clearScratchRect(x - r - 1, y - r - 1, x + r + 1, y + r + 1);
        U8G2::setDrawColor(1); U8G2::drawCircle(x, y, r);
        stampScratchRect(x - r - 1, y - r - 1, x + r + 1, y + r + 1);
    }
    void drawDisc(int x, int y, int r) {
        clearScratchRect(x - r - 1, y - r - 1, x + r + 1, y + r + 1);
        U8G2::setDrawColor(1); U8G2::drawDisc(x, y, r);
        stampScratchRect(x - r - 1, y - r - 1, x + r + 1, y + r + 1);
    }
    void drawLine(int x0, int y0, int x1, int y1) {
        const int lx = x0 < x1 ? x0 : x1, rx = x0 > x1 ? x0 : x1;
        const int ty = y0 < y1 ? y0 : y1, by = y0 > y1 ? y0 : y1;
        clearScratchRect(lx - 1, ty - 1, rx + 1, by + 1);
        U8G2::setDrawColor(1); U8G2::drawLine(x0, y0, x1, y1);
        stampScratchRect(lx - 1, ty - 1, rx + 1, by + 1);
    }
    void drawTriangle(int x0, int y0, int x1, int y1, int x2, int y2) {
        int lx = x0 < x1 ? x0 : x1; if (x2 < lx) lx = x2;
        int rx = x0 > x1 ? x0 : x1; if (x2 > rx) rx = x2;
        int ty = y0 < y1 ? y0 : y1; if (y2 < ty) ty = y2;
        int by = y0 > y1 ? y0 : y1; if (y2 > by) by = y2;
        clearScratchRect(lx - 1, ty - 1, rx + 1, by + 1);
        U8G2::setDrawColor(1); U8G2::drawTriangle(x0, y0, x1, y1, x2, y2);
        stampScratchRect(lx - 1, ty - 1, rx + 1, by + 1);
    }

    void sendBuffer() { tftBlitRect(0, 39, 0, 127); }
    void setContrast(uint8_t c) {
        const uint8_t next = (c <= 30) ? 55 : (c <= 90) ? 88 : 100;
        if (next != tftBrightPct) { tftBrightPct = next; rebuildTftLut(); contrastDirty = true; }
    }
    bool takeContrastDirty() {
        const bool d = contrastDirty;
        contrastDirty = false;
        return d;
    }
};

extern VirtualU8g2 display;

// Cached 4-color 1:1 native 40x40 rabbit sprite blitter (1=Ink, 2=Fur, 3=Blush, 4=Biscuit).
class ColorSpriteBlitter {
    uint8_t pixels[40][40]{};
    int cached = -1;
    void cache(uint8_t frame) {
        if (cached == int(frame)) return;
        cached = int(frame);
        const char* art = pocketpal::SPRITES[frame % pocketpal::SPRITE_COUNT];
        static const uint8_t kMap[5] = {
            0, pocketpal::Pal::Ink, pocketpal::Pal::Fur, pocketpal::Pal::Blush, pocketpal::Pal::Biscuit
        };
        for (int y = 0; y < 40; ++y)
            for (int x = 0; x < 40; ++x)
                pixels[y][x] = kMap[pocketpal::spritePixel(art, unsigned(y * 40 + x)) % 5u];
    }
public:
    void draw(uint8_t frame, int x, int y, bool flip) {
        cache(frame);
        for (int sy = 0; sy < 40; ++sy) {
            const int dy = y + sy;
            if (unsigned(dy) >= 128u) continue;
            for (int sx = 0; sx < 40; ++sx) {
                const int dx = x + sx;
                if (unsigned(dx) >= 160u) continue;
                const uint8_t c = pixels[sy][flip ? (39 - sx) : sx];
                if (c) colorBuf[dy][dx] = c;
            }
        }
    }
};

static ColorSpriteBlitter spriteBlitter;
inline void drawSprite(uint8_t frame, int x, int y, bool flip) { spriteBlitter.draw(frame, x, y, flip); }

struct DirtyRect { uint8_t q0, q1, y0, y1; };

inline void flushDisplay() {
    const uint32_t start = micros();
    ++displayFrames;
    if (!displaySynced || display.takeContrastDirty()) {
        display.sendBuffer();
        memcpy(previousBuffer, colorBuf, sizeof(previousBuffer));
        displaySynced = true;
    } else {
        DirtyRect rects[28];
        unsigned rectCount = 0;

        for (unsigned y = 0; y < 128; ++y) {
            const uint8_t* curRow = colorBuf[y];
            const uint8_t* prevRow = previousBuffer[y];
            uint64_t dirtyBits = 0;
            for (unsigned q = 0; q < 40; ++q) {
                uint32_t cw, pw;
                memcpy(&cw, curRow + (q << 2), 4);
                memcpy(&pw, prevRow + (q << 2), 4);
                if (cw != pw) dirtyBits |= (1ULL << q);
            }
            if (!dirtyBits) continue;

            unsigned q = 0;
            while (q < 40) {
                if (!(dirtyBits & (1ULL << q))) { ++q; continue; }
                const uint8_t q0 = uint8_t(q);
                uint8_t q1 = q0;
                ++q;
                while (q < 40) {
                    unsigned gap = 0;
                    while (q + gap < 40 && !(dirtyBits & (1ULL << (q + gap))) && gap < 3) ++gap;
                    if (gap < 3 && q + gap < 40) { q += gap; q1 = uint8_t(q++); }
                    else break;
                }
                bool merged = false;
                for (unsigned r = 0; r < rectCount; ++r) {
                    DirtyRect& dr = rects[r];
                    const int dq0 = int(dr.q0) - int(q0), dq1 = int(dr.q1) - int(q1);
                    if (int(dr.y1) >= int(y) - 2 && dq0 >= -1 && dq0 <= 1 && dq1 >= -1 && dq1 <= 1) {
                        if (q0 < dr.q0) dr.q0 = q0;
                        if (q1 > dr.q1) dr.q1 = q1;
                        dr.y1 = uint8_t(y);
                        merged = true;
                        break;
                    }
                }
                if (!merged && rectCount < 28) rects[rectCount++] = {q0, q1, uint8_t(y), uint8_t(y)};
                else if (!merged) { rectCount = 29; break; }
            }
            if (rectCount > 28) break;
        }
        if (!rectCount) { ++displaySkipped; return; }

        uint32_t dirtyQuadLines = 0;
        if (rectCount <= 28) {
            for (unsigned r = 0; r < rectCount; ++r)
                dirtyQuadLines += uint32_t(rects[r].q1 - rects[r].q0 + 1u) * uint32_t(rects[r].y1 - rects[r].y0 + 1u);
        }
        if (rectCount > 28 || dirtyQuadLines >= 3072u) {
            display.sendBuffer();
        } else {
            for (unsigned r = 0; r < rectCount; ++r)
                tftBlitRect(rects[r].q0, rects[r].q1, rects[r].y0, rects[r].y1);
        }
        memcpy(previousBuffer, colorBuf, sizeof(previousBuffer));
    }
    ++displayTransfers;
    const uint32_t us = micros() - start;
    displayMicros += us;
    if (us > displayPeak) displayPeak = us;
}

// ============================================================================
// Retro Handheld Pixel-Art Window, Bevel, Dither, Keycap & Gauge Primitives
// ============================================================================

inline void fitText(int x, int y, int width, const char* text) {
    if (!text || width <= 0) return;
    char b[64]; snprintf(b, sizeof(b), "%s", text); unsigned n = strlen(b);
    if (display.getStrWidth(b) > width) {
        while (n && display.getStrWidth(b) + display.getStrWidth("..") > width) b[--n] = 0;
        if (n + 2 < sizeof(b)) { b[n++] = '.'; b[n++] = '.'; b[n] = 0; }
    }
    display.drawStr(x, y, b);
}

inline void rightText(int x, int y, const char* str) {
    if (!str) return;
    display.drawStr(x - display.getStrWidth(str), y, str);
}

inline void centerLine(int y, const char* str) {
    if (!str || !str[0]) return;
    char b[64]; snprintf(b, sizeof(b), "%s", str); unsigned n = strlen(b);
    if (display.getStrWidth(b) > 152) {
        while (n && display.getStrWidth(b) + display.getStrWidth("..") > 152) b[--n] = 0;
        if (n + 2 < sizeof(b)) { b[n++] = '.'; b[n++] = '.'; b[n] = 0; }
    }
    int x = (160 - display.getStrWidth(b)) / 2;
    display.drawStr(x < 2 ? 2 : x, y, b);
}

// Bayer 2x2 pixel-art dither fill for sky gradients, floor shadows & retro headers.
inline void retroDitherBand(int x, int y, int w, int h, uint8_t colA, uint8_t colB, uint8_t density = 2) {
    for (int dy = 0; dy < h; ++dy) {
        const int py = y + dy;
        if (unsigned(py) >= 128u) continue;
        for (int dx = 0; dx < w; ++dx) {
            const int px = x + dx;
            if (unsigned(px) >= 160u) continue;
            const unsigned pat = ((px & 1) << 1) | (py & 1);
            const bool useB = (density == 1) ? (pat == 3) : (density == 3) ? (pat != 0) : (((px + py) & 1) != 0);
            colorBuf[py][px] = useB ? colB : colA;
        }
    }
}

// Authentic 16-bit handheld notched pixel window with inner highlight, bottom bevel & drop shadow.
inline void retroWindow(int x, int y, int w, int h, uint8_t bgCol, uint8_t borderCol, uint8_t hiCol, uint8_t loCol, bool shadow = true) {
    if (w < 4 || h < 4) return;
    if (shadow) {
        display.setColor(pocketpal::Pal::Line);
        display.drawHLine(x + 2, y + h, w - 3);
        display.drawVLine(x + w, y + 2, h - 3);
    }
    display.setColor(bgCol);
    display.drawBox(x + 1, y + 1, w - 2, h - 2);
    display.setColor(hiCol);
    display.drawHLine(x + 2, y + 1, w - 4);
    display.drawVLine(x + 1, y + 2, h - 4);
    display.setColor(loCol);
    display.drawHLine(x + 2, y + h - 2, w - 4);
    display.drawVLine(x + w - 2, y + 2, h - 4);
    display.setColor(borderCol);
    display.drawHLine(x + 1, y, w - 2);
    display.drawHLine(x + 1, y + h - 1, w - 2);
    display.drawVLine(x, y + 1, h - 2);
    display.drawVLine(x + w - 1, y + 1, h - 2);
    display.drawPixel(x + 1, y + 1);
    display.drawPixel(x + w - 2, y + 1);
    display.drawPixel(x + 1, y + h - 2);
    display.drawPixel(x + w - 2, y + h - 2);
}

// Tactile handheld cartridge slot: raised cream card when idle, deep espresso + glowing accent bar when active.
inline void retroSlotCard(int x, int y, int w, int h, bool active, uint8_t accent = pocketpal::Pal::Carrot) {
    using namespace pocketpal;
    if (!active) {
        retroWindow(x, y, w, h, Pal::Card, Pal::TrimDay, Pal::Fur, Pal::SoftCard, true);
    } else {
        retroWindow(x, y, w, h, Pal::Ink, Pal::Ink, Pal::TrimDay, Pal::Ink, true);
        display.setColor(accent);
        display.drawBox(x + 2, y + 3, 2, h - 6);
        display.drawPixel(x + w - 4, y + 3);
    }
}

// Glossy 16-bit handheld segmented gauge (top highlight row + rich fill + 25% notches).
inline void retroGauge(int x, int y, int w, int h, unsigned value, unsigned total, uint8_t fillCol, uint8_t hiCol) {
    using namespace pocketpal;
    if (w < 6 || h < 5) return;
    display.setColor(Pal::SoftCard);
    display.drawBox(x + 1, y + 1, w - 2, h - 2);
    display.setColor(Pal::TrimDay);
    display.drawHLine(x + 1, y, w - 2);
    display.drawHLine(x + 1, y + h - 1, w - 2);
    display.drawVLine(x, y + 1, h - 2);
    display.drawVLine(x + w - 1, y + 1, h - 2);
    display.setColor(Pal::Line);
    for (int q = 1; q <= 3; ++q) {
        const int tx = x + 1 + ((w - 2) * q) / 4;
        display.drawPixel(tx, y + 1);
        display.drawPixel(tx, y + h - 2);
    }
    if (total && value) {
        const unsigned clamped = value > total ? total : value;
        const int fillW = int((uint64_t(w - 2) * clamped) / total);
        if (fillW > 0) {
            display.setColor(fillCol);
            display.drawBox(x + 1, y + 1, fillW, h - 2);
            if (h >= 6 && fillW >= 2) {
                display.setColor(hiCol);
                display.drawHLine(x + 1, y + 1, fillW - 1);
            }
            if (fillW < w - 2) {
                display.setColor(Pal::Ink);
                display.drawVLine(x + 1 + fillW, y + 1, h - 2);
            }
        }
    }
    display.resetPen();
}

// Physical handheld console keycap badge (e.g. [2x] ok) — returns next X position.
inline int retroKeycap(int x, int y, const char* cap, const char* label, uint8_t capBg = pocketpal::Pal::Card, uint8_t capFg = pocketpal::Pal::Ink) {
    using namespace pocketpal;
    display.setFont(u8g2_font_5x7_tr);
    const int cw = display.getStrWidth(cap) + 6;
    display.setColor(Pal::TrimDay);
    display.drawHLine(x + 1, y + 10, cw - 2);
    display.drawBox(x, y + 1, cw, 9);
    display.setColor(capBg);
    display.drawBox(x + 1, y + 1, cw - 2, 8);
    display.setColor(capBg == Pal::Card ? Pal::Fur : capBg);
    display.drawHLine(x + 1, y + 1, cw - 2);
    display.setColor(capFg);
    display.drawStr(x + 3, y + 8, cap);

    int nx = x + cw + 3;
    if (label && label[0]) {
        display.setFont(u8g2_font_5x7_tr);
        display.setColor(Pal::Ink);
        display.drawStr(nx, y + 8, label);
        nx += display.getStrWidth(label) + 4;
    }
    return nx;
}

// Miniature cozy room diorama backdrop inside menu portrait frames (so 40x40 1:1 rabbit stands on a real floor!).
inline void retroPortraitStage(int x, int y, int w, int h, bool night = false) {
    using namespace pocketpal;
    retroWindow(x, y, w, h, night ? Pal::WallNight : Pal::WallDay, Pal::TrimDay,
                night ? Pal::Muted : Pal::Fur, night ? Pal::TrimNight : Pal::Biscuit, true);
    const int floorH = 12;
    const int railY = y + h - floorH - 4;
    display.setColor(night ? Pal::TrimNight : Pal::Paper);
    for (int sx = x + 4; sx < x + w - 4; sx += 6) {
        display.drawVLine(sx, y + 2, railY - (y + 2));
    }
    display.setColor(night ? Pal::TrimNight : Pal::TrimDay);
    display.drawHLine(x + 2, railY, w - 4);
    display.setColor(night ? Pal::FloorNight : Pal::FloorDay);
    display.drawBox(x + 2, railY + 1, w - 4, h - (railY - y) - 3);
    if (w >= 36) {
        display.setColor(Pal::Rose);
        display.drawHLine(x + 7, y + h - 6, w - 14);
        display.drawHLine(x + 5, y + h - 5, w - 10);
        display.setColor(Pal::Fur);
        display.drawHLine(x + 9, y + h - 5, w - 18);
    }
}