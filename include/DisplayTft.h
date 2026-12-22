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

// 32-color Cozy PocketPal hardware palette.
namespace Pal {
    enum Index : uint8_t {
        Paper      = 0,  // #F8EDDD warm cream UI canvas
        Ink        = 1,  // #3D241C crisp dark espresso text & sprite outline
        Fur        = 2,  // #FFF6E8 rabbit soft cream fur & bright highlights
        Blush      = 3,  // #EC8C96 rabbit rosy inner ears, cheeks & hearts
        Biscuit    = 4,  // #E8C4A6 rabbit paw shading, books & warm sand
        Muted      = 5,  // #7D6054 secondary cocoa text & ticks
        Line       = 6,  // #D8C2AA card borders & rules
        Card       = 7,  // #FFFAF2 elevated card fill
        SoftCard   = 8,  // #EFE0CC recessed header/footer/meter track
        WallDay    = 9,  // #EFDDC8 daytime burrow wall
        FloorDay   = 10, // #CBA386 daytime oak floor
        PlankDay   = 11, // #B2866C floor plank seams & contact shadow
        TrimDay    = 12, // #755247 chestnut wood trim
        SkyDay     = 13, // #BFE0D6 daytime window sky
        SunGold    = 14, // #F5C85C sun, coins, stars, lamp & streak gold
        Leaf       = 15, // #6D8856 sage foliage, habit/quest fills & checks
        LeafLight  = 16, // #9BB680 distant hill & sprout highlight
        LeafDark   = 17, // #4F6B46 pine woods & deep leaves
        Rose       = 18, // #D67A84 woven rug, curtains, bed & hearts
        RoseSoft   = 19, // #F6DCE0 curtain pelmet & soft rose pill
        Terracotta = 20, // #C97862 flower pot & warm book spine
        Carrot     = 21, // #EB8A44 carrots, focus timer & active dial accent
        WallNight  = 22, // #6E657C nighttime burrow wall
        FloorNight = 23, // #84707B nighttime burrow floor
        TrimNight  = 24, // #453A50 nighttime wood trim
        SkyNight   = 25, // #3F4866 midnight window & dusk coast
        MoonGlow   = 26, // #FFF0AD crescent moon, stars & fireflies
        Water      = 27, // #5D96AD lake water, rain & energy meter
        WaterSoft  = 28, // #C4DFE3 aquarium glass water & wave foam
        WaterDeep  = 29, // #3B6B82 deep lake & storm clouds
        Berry      = 30, // #8A5A8E sleep zZ, moon koi & synth accent
        RedAlert   = 31, // #C94A4A bite alert, error & cancel
        Count      = 32
    };

    static constexpr uint32_t kRgb24[Count] = {
        0xF8EDDD, 0x3D241C, 0xFFF6E8, 0xEC8C96, 0xE8C4A6, 0x7D6054, 0xD8C2AA, 0xFFFAF2,
        0xEFE0CC, 0xEFDDC8, 0xCBA386, 0xB2866C, 0x755247, 0xBFE0D6, 0xF5C85C, 0x6D8856,
        0x9BB680, 0x4F6B46, 0xD67A84, 0xF6DCE0, 0xC97862, 0xEB8A44, 0x6E657C, 0x84707B,
        0x453A50, 0x3F4866, 0xFFF0AD, 0x5D96AD, 0xC4DFE3, 0x3B6B82, 0x8A5A8E, 0xC94A4A
    };
}

extern Adafruit_ST7735 tft;

// 20 KB native 160x128 indexed color canvas + 20 KB previous-frame shadow for 2D dirty-rect diffing.
alignas(4) static uint8_t colorBuf[128][160];
alignas(4) static uint8_t previousBuffer[128][160];
alignas(4) static uint16_t palBE[Pal::Count];
alignas(4) static uint16_t tftChunkBuf[160 * 16];
static uint32_t displayRects = 0, displayPixels = 0;
static uint8_t tftBrightPct = 90;

static inline uint16_t bswap16_(uint16_t v) { return uint16_t((v << 8) | (v >> 8)); }

static inline uint16_t pack565BE_(uint32_t r8, uint32_t g8, uint32_t b8) {
    #if POCKETPAL_TFT_BGR
    const uint32_t tmp = r8; r8 = b8; b8 = tmp;
    #endif
    const uint16_t v = uint16_t(((r8 & 0xF8u) << 8) | ((g8 & 0xFCu) << 3) | (b8 >> 3));
    return bswap16_(v);
}

static inline void rebuildTftLut() {
    for (unsigned i = 0; i < Pal::Count; ++i) {
        const uint32_t hex = Pal::kRgb24[i];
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
    uint8_t fgCol = Pal::Ink;
    uint8_t bgCol = Pal::Paper;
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
        tft.fillScreen(bswap16_(palBE[Pal::Paper]));
        initDisplay();
        U8G2::clearBuffer();
        U8G2::setDrawColor(1);
        clearBuffer();
    }

    void resetPen() { fgCol = Pal::Ink; bgCol = Pal::Paper; drawMode = 1; }
    void setColor(uint8_t c) { fgCol = c & 31u; drawMode = 1; }
    void setPen(uint8_t fg, uint8_t bg) { fgCol = fg & 31u; bgCol = bg & 31u; drawMode = 1; }
    void setDrawColor(uint8_t c) { drawMode = (c != 0) ? 1 : 0; }
    uint8_t activeColor() const { return pen(); }

    void clearBuffer(uint8_t fillCol = Pal::Paper) {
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
        const uint8_t next = (c <= 30) ? 54 : (c <= 90) ? 88 : 100;
        if (next != tftBrightPct) { tftBrightPct = next; rebuildTftLut(); contrastDirty = true; }
    }
    bool takeContrastDirty() {
        const bool d = contrastDirty;
        contrastDirty = false;
        return d;
    }
};

extern VirtualU8g2 display;

// Cached 4-color 40x40 rabbit sprite blitter (1=Ink, 2=Fur, 3=Blush, 4=Biscuit).
class ColorSpriteBlitter {
    uint8_t pixels[40][40]{};
    int cached = -1;
    void cache(uint8_t frame) {
        if (cached == int(frame)) return;
        cached = int(frame);
        const char* art = pocketpal::SPRITES[frame % pocketpal::SPRITE_COUNT];
        static const uint8_t kMap[5] = {0, Pal::Ink, Pal::Fur, Pal::Blush, Pal::Biscuit};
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
inline void drawSprite(uint8_t frame, int x, int y, bool flip) {
    spriteBlitter.draw(frame, x, y, flip);
}

static bool displaySynced = false;
static uint32_t displayFrames = 0, displayTransfers = 0, displaySkipped = 0, displayMicros = 0, displayPeak = 0;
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
                if (!merged && rectCount < 28) {
                    rects[rectCount++] = {q0, q1, uint8_t(y), uint8_t(y)};
                } else if (!merged) {
                    rectCount = 29;
                    break;
                }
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
