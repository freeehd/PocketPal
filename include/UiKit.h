#pragma once

// TEMP: Retro display experiment — current sprites disabled.
// #include "UiSprites.h"
#include "RetroSprites.h"
#include "MotionUi.h"
#include "ChecklistUI.h"
#include "Life.h"

extern pocketpal::MotionCore& motionStateRef_(); // forward if needed; we use globals directly below

// TEMP: Retro display experiment — fitText/rightText/centerLine now come from RetroDisplay.h.
#if 0
inline void fitText(int x, int y, int width, const char* text) {
    char b[64]; snprintf(b, sizeof(b), "%s", text); unsigned n = strlen(b);
    if (display.getStrWidth(b) > width) {
        while (n && display.getStrWidth(b) + display.getStrWidth("~") > width) b[--n] = 0;
        if (n < sizeof(b) - 1) { b[n++] = '~'; b[n] = 0; }
    }
    display.drawStr(x, y, b);
}

inline void rightText(int x, int y, const char* str) {
    display.drawStr(x - display.getStrWidth(str), y, str);
}

inline void centerLine(int y, const char* str) {
    char b[64]; snprintf(b, sizeof(b), "%s", str); unsigned n = strlen(b);
    if (display.getStrWidth(b) > 154) {
        while (n && display.getStrWidth(b) + display.getStrWidth("~") > 154) b[--n] = 0;
        if (n < sizeof(b) - 1) { b[n++] = '~'; b[n] = 0; }
    }
    int x = (160 - display.getStrWidth(b)) / 2;
    display.drawStr(x < 0 ? 0 : x, y, b);
}
#endif

// Retro handheld pixel-beveled card with 1px drop shadow and notched corners.
inline void drawRetroCard(int x, int y, int w, int h, bool on, uint8_t accent = Pal::Carrot) {
    if (!on) {
        display.setColor(Pal::Line); display.drawRBox(x + 1, y + 1, w, h, 2);
        display.setColor(Pal::Card); display.drawRBox(x, y, w, h, 2);
        display.setColor(Pal::TrimDay); display.drawRFrame(x, y, w, h, 2);
        display.setColor(Pal::Fur); display.drawHLine(x + 2, y + 1, w - 4);
    } else {
        display.setColor(Pal::Ink); display.drawRBox(x, y, w, h, 2);
        display.setColor(accent); display.drawBox(x + 2, y + 3, 3, h - 6);
        display.setColor(Pal::Biscuit); display.drawHLine(x + 2, y + 1, w - 4);
    }
}

inline void drawIconBadge(unsigned k, int x, int y, bool active) {
    const uint8_t acc = iconAccentColor(k);
    display.setColor(Pal::Ink); display.drawRFrame(x, y, 16, 16, 2);
    display.setColor(active ? acc : Pal::SoftCard); display.drawBox(x + 1, y + 1, 14, 14);
    display.setColor(Pal::Fur); display.drawHLine(x + 1, y + 1, 14);
    drawColorIcon(k, x + 2, y + 2);
}

// Segmented retro handheld progress bar.
inline void teMeterColor(int x, int y, int w, int h, unsigned value, unsigned total, uint8_t fillCol) {
    display.setColor(Pal::Ink); display.drawRFrame(x, y, w, h, 2);
    display.setColor(Pal::SoftCard); display.drawBox(x + 1, y + 1, w - 2, h - 2);
    if (total && value) {
        const unsigned clamped = value > total ? total : value;
        const int fill = int((uint64_t(w - 2) * clamped) / total);
        if (fill > 0) {
            display.setColor(fillCol); display.drawBox(x + 1, y + 1, fill, h - 2);
            display.setColor(Pal::Fur); display.drawHLine(x + 1, y + 1, fill);
        }
    }
    // Retro segment ticks every 12px.
    display.setColor(Pal::Ink);
    for (int tx = x + 12; tx < x + w - 2; tx += 12) {
        display.drawVLine(tx, y + 1, h - 2);
    }
    display.setPen(Pal::Ink, Pal::Fur);
}

inline void teMeter(int x, int y, int w, int h, unsigned value, unsigned total) {
    teMeterColor(x, y, w, h, value, total, (total && value >= total) ? Pal::Leaf : Pal::Carrot);
}
inline void meter(int x, int y, int w, unsigned value, unsigned total) { teMeter(x, y, w, 7, value, total); }

inline void checkIcon(int x, int y, pocketpal::CheckState state, unsigned stage = 6) {
    const uint8_t saved = display.activeColor();
    if (state == pocketpal::CheckState::OffDay) {
        display.setColor(Pal::Muted);
        display.drawHLine(x + 3, y + 6, 7);
        display.setColor(saved); return;
    }
    if (state == pocketpal::CheckState::Done) {
        display.setColor(Pal::Ink); display.drawRFrame(x, y, 13, 13, 2);
        display.setColor(Pal::Leaf); display.drawBox(x + 1, y + 1, 11, 11);
        display.setColor(Pal::Fur);
        const int cx[] = {3, 4, 5, 6, 7, 8, 9}, cy[] = {6, 7, 8, 7, 6, 5, 4};
        for (unsigned i = 0; i <= stage && i < 7; i++) {
            display.drawPixel(x + cx[i], y + cy[i]);
            display.drawPixel(x + cx[i], y + cy[i] + 1);
        }
    } else {
        display.setColor(Pal::Ink); display.drawRFrame(x, y, 13, 13, 2);
        display.setColor(Pal::Paper); display.drawBox(x + 1, y + 1, 11, 11);
    }
    display.setColor(saved);
}

inline void teAccordionDock4_160(float slotPos, int outX[4], int outW[4]) {
    float s = slotPos < 0.0f ? 0.0f : (slotPos > 3.0f ? 3.0f : slotPos);
    int totalW = 0, best = 0;
    float bestW = -1.0f;
    for (int i = 0; i < 4; ++i) {
        float d = fabsf(s - float(i));
        float w = 1.0f - d; if (w < 0.0f) w = 0.0f;
        w = w * w * (3.0f - 2.0f * w);
        float fw = 28.0f + 38.0f * w;
        outW[i] = int(fw + 0.5f);
        totalW += outW[i];
        if (fw > bestW) { bestW = fw; best = i; }
    }
    outW[best] += (150 - totalW);
    int cx = 2;
    for (int i = 0; i < 4; ++i) { outX[i] = cx; cx += outW[i] + 2; }
}

// Native 40x40 4-color rabbit portrait.
inline void thumbnail(pocketpal::Clip c, uint32_t now, int x, int y) {
    const pocketpal::AnimClip& a = pocketpal::clipData(c);
    const uint8_t frame = pocketpal::sampleClip(c, now % a.total).frame;
    drawSprite(frame, x, y, false);
}
