#pragma once

// TEMP: Retro display experiment.
// This file was empty when the RetroDisplay experiment was wired in. It is
// temporarily populated with the existing UiSprites.h icon set so the build
// stays intact; replace the body with the intended retro sprites when ready.
#include "RetroDisplay.h"
#include "Weather.h"

// Multi-color 12x12 outlined pixel-art icons + cozy handheld sprites.
// Each icon uses crisp espresso (Ink) outlines, cream (Fur) highlights, and semantic fills.

inline uint8_t iconAccentColor(unsigned k) {
    switch (k) {
        case 0: return Pal::Rose;        // Heart / Buddy
        case 1: return Pal::Carrot;      // Focus clock
        case 2: case 3: return Pal::Leaf;// Habits / Tasks
        case 4: return Pal::SunGold;     // Quests trophy
        case 5: return Pal::LeafDark;    // World mountain
        case 6: return Pal::Terracotta;  // Bag
        case 7: return Pal::Rose;        // Shop / Craft
        case 8: return Pal::Water;       // Stats bars
        case 10: return Pal::WaterDeep;  // Wi-Fi
        case 11: return Pal::Berry;      // Studio reel
        case 13: return Pal::Carrot;     // Carrot / Feed
        case 14: return Pal::Leaf;       // Play handheld
        case 15: return Pal::Berry;      // Rest moon
        case 16: return Pal::Water;      // Fish / Lake
        case 17: return Pal::Berry;      // 8-bit Music notes
        default: return Pal::Muted;      // Settings / Help
    }
}

inline void px(int x, int y, uint8_t c) {
    if (unsigned(x) < 160u && unsigned(y) < 128u) colorBuf[y][x] = c;
}

inline void drawBurrowHeart(int x, int y) {
    display.setColor(Pal::Ink);
    display.drawHLine(x, y, 2); display.drawHLine(x + 4, y, 2);
    display.drawPixel(x - 1, y + 1); display.drawPixel(x + 2, y + 1); display.drawPixel(x + 3, y + 1); display.drawPixel(x + 6, y + 1);
    display.drawPixel(x - 1, y + 2); display.drawPixel(x + 6, y + 2);
    display.drawPixel(x, y + 3); display.drawPixel(x + 5, y + 3);
    display.drawPixel(x + 1, y + 4); display.drawPixel(x + 4, y + 4);
    display.drawHLine(x + 2, y + 5, 2);
    display.setColor(Pal::Rose);
    display.drawBox(x, y + 1, 2, 2); display.drawBox(x + 4, y + 1, 2, 2);
    display.drawHLine(x + 1, y + 3, 4); display.drawHLine(x + 2, y + 4, 2);
    px(x, y + 1, Pal::Fur);
}

inline void drawBurrowSparkle(int x, int y) {
    display.setColor(Pal::SunGold);
    display.drawVLine(x, y - 2, 5);
    display.drawHLine(x - 2, y, 5);
    px(x, y, Pal::Fur);
}

inline void drawCoinIcon(int x, int y) {
    display.setColor(Pal::Ink);
    display.drawRFrame(x, y, 8, 9, 2);
    display.setColor(Pal::SunGold);
    display.drawBox(x + 1, y + 1, 6, 7);
    display.setColor(Pal::Fur);
    display.drawVLine(x + 2, y + 2, 4);
    display.setColor(Pal::Carrot);
    display.drawVLine(x + 4, y + 2, 5);
}

inline void drawColorIcon(unsigned k, int x, int y) {
    const uint8_t saved = display.activeColor();
    switch (k) {
    case 0: // Heart
        drawBurrowHeart(x + 3, y + 3);
        break;
    case 1: // Focus Clock
        display.setColor(Pal::Ink); display.drawCircle(x + 6, y + 6, 5);
        display.setColor(Pal::Carrot); display.drawDisc(x + 6, y + 6, 4);
        display.setColor(Pal::Fur); display.drawDisc(x + 6, y + 6, 3);
        display.setColor(Pal::Ink); display.drawVLine(x + 6, y + 4, 3); display.drawHLine(x + 6, y + 6, 2);
        break;
    case 2: case 3: // Checklist / Scroll
        display.setColor(Pal::Ink); display.drawRFrame(x + 1, y + 1, 10, 10, 1);
        display.setColor(Pal::Fur); display.drawBox(x + 2, y + 2, 8, 8);
        display.setColor(Pal::Leaf); display.drawBox(x + 3, y + 3, 2, 2); display.drawBox(x + 3, y + 6, 2, 2);
        display.setColor(Pal::Muted); display.drawHLine(x + 6, y + 4, 3); display.drawHLine(x + 6, y + 7, 3);
        break;
    case 4: // Trophy
        display.setColor(Pal::Ink); display.drawFrame(x + 2, y + 1, 8, 6);
        display.setColor(Pal::SunGold); display.drawBox(x + 3, y + 2, 6, 4);
        px(x + 4, y + 2, Pal::Fur);
        display.setColor(Pal::Carrot); display.drawVLine(x + 5, y + 7, 2); display.drawVLine(x + 6, y + 7, 2);
        display.setColor(Pal::TrimDay); display.drawHLine(x + 3, y + 9, 6);
        break;
    case 5: // Explore / Mountain
        display.setColor(Pal::SkyDay); display.drawBox(x + 1, y + 1, 10, 9);
        display.setColor(Pal::LeafDark); display.drawTriangle(x + 1, y + 10, x + 5, y + 3, x + 9, y + 10);
        display.setColor(Pal::Leaf); display.drawTriangle(x + 5, y + 10, x + 8, y + 5, x + 11, y + 10);
        display.setColor(Pal::Fur); px(x + 5, y + 4, Pal::Fur);
        display.setColor(Pal::SunGold); display.drawBox(x + 9, y + 2, 2, 2);
        break;
    case 6: // Backpack
        display.setColor(Pal::Ink); display.drawRFrame(x + 2, y + 3, 8, 8, 1);
        display.setColor(Pal::Terracotta); display.drawBox(x + 3, y + 4, 6, 6);
        display.setColor(Pal::Biscuit); display.drawBox(x + 3, y + 4, 6, 3);
        display.setColor(Pal::SunGold); display.drawHLine(x + 5, y + 6, 2);
        display.setColor(Pal::TrimDay); display.drawHLine(x + 4, y + 2, 4);
        break;
    case 7: // Gift / Shop
        display.setColor(Pal::Ink); display.drawFrame(x + 2, y + 4, 8, 7);
        display.setColor(Pal::Rose); display.drawBox(x + 3, y + 5, 6, 5);
        display.setColor(Pal::RoseSoft); display.drawHLine(x + 1, y + 3, 10);
        display.setColor(Pal::SunGold); display.drawVLine(x + 5, y + 3, 7); display.drawVLine(x + 6, y + 3, 7);
        display.drawHLine(x + 3, y + 2, 2); display.drawHLine(x + 7, y + 2, 2);
        break;
    case 8: // Stats Bars
        display.setColor(Pal::Rose); display.drawBox(x + 1, y + 6, 2, 5);
        display.setColor(Pal::Water); display.drawBox(x + 4, y + 4, 2, 7);
        display.setColor(Pal::Carrot); display.drawBox(x + 7, y + 2, 2, 9);
        display.setColor(Pal::Leaf); display.drawBox(x + 10, y + 5, 2, 6);
        break;
    case 9: // Settings Sliders
        for (int i = 0; i < 3; ++i) {
            display.setColor(Pal::Muted); display.drawHLine(x + 1, y + 2 + i * 3, 10);
            display.setColor(i == 0 ? Pal::Carrot : i == 1 ? Pal::Water : Pal::Leaf);
            display.drawBox(x + 2 + i * 3, y + 1 + i * 3, 3, 3);
        }
        break;
    case 10: // Wi-Fi
        display.setColor(Pal::Water);
        display.drawHLine(x + 2, y + 3, 8); px(x + 1, y + 4, Pal::Water); px(x + 10, y + 4, Pal::Water);
        display.drawHLine(x + 3, y + 6, 6); px(x + 2, y + 7, Pal::Water); px(x + 9, y + 7, Pal::Water);
        display.setColor(Pal::SunGold); display.drawBox(x + 5, y + 9, 2, 2);
        break;
    case 11: // Studio Clapper
        display.setColor(Pal::Ink); display.drawBox(x + 1, y + 3, 10, 8);
        display.setColor(Pal::Fur); display.drawHLine(x + 2, y + 4, 2); display.drawHLine(x + 6, y + 4, 2);
        display.setColor(Pal::Rose); display.drawTriangle(x + 4, y + 6, x + 4, y + 10, x + 8, y + 8);
        break;
    case 13: // Carrot
        display.setColor(Pal::Leaf); display.drawLine(x + 7, y + 3, x + 9, y + 1); display.drawLine(x + 8, y + 4, x + 11, y + 3);
        display.setColor(Pal::Carrot); display.drawTriangle(x + 2, y + 10, x + 5, y + 3, x + 9, y + 7);
        px(x + 5, y + 5, Pal::SunGold);
        break;
    case 14: // Handheld Game
        display.setColor(Pal::Ink); display.drawRFrame(x + 2, y + 1, 8, 10, 1);
        display.setColor(Pal::Rose); display.drawBox(x + 3, y + 2, 6, 8);
        display.setColor(Pal::SkyDay); display.drawBox(x + 4, y + 3, 4, 3);
        display.setColor(Pal::Ink); px(x + 4, y + 8, Pal::Ink); px(x + 7, y + 7, Pal::SunGold);
        break;
    case 15: // Rest Moon
        display.setColor(Pal::Berry); display.drawDisc(x + 6, y + 6, 5);
        display.setColor(Pal::MoonGlow); display.drawDisc(x + 5, y + 6, 3);
        display.setColor(Pal::Berry); display.drawDisc(x + 7, y + 5, 2);
        px(x + 9, y + 3, Pal::SunGold);
        break;
    case 16: // Fish
        display.setColor(Pal::Water); display.drawRBox(x + 2, y + 4, 7, 5, 2);
        display.drawTriangle(x + 8, y + 6, x + 11, y + 3, x + 11, y + 9);
        px(x + 4, y + 5, Pal::Fur);
        break;
    case 17: // Music Note
        display.setColor(Pal::Berry);
        display.drawBox(x + 2, y + 8, 3, 3); display.drawBox(x + 7, y + 7, 3, 3);
        display.drawVLine(x + 4, y + 2, 7); display.drawVLine(x + 9, y + 1, 7);
        display.drawLine(x + 4, y + 2, x + 9, y + 1); display.drawLine(x + 4, y + 3, x + 9, y + 2);
        break;
    default: // Guidebook / Help
        display.setColor(Pal::Terracotta); display.drawRBox(x + 2, y + 2, 8, 9, 1);
        display.setColor(Pal::Fur); display.drawBox(x + 4, y + 3, 5, 7);
        display.setColor(Pal::Ink); display.drawVLine(x + 3, y + 2, 9);
        break;
    }
    display.setColor(saved);
}

inline void weatherIcon(int x, int y, pocketpal::WeatherKind kind, bool day) {
    if (kind == pocketpal::WeatherKind::Clear) {
        if (day) {
            display.setColor(Pal::Carrot); display.drawDisc(x + 4, y + 4, 2);
            display.setColor(Pal::SunGold);
            display.drawPixel(x + 4, y); display.drawPixel(x + 4, y + 8); display.drawPixel(x, y + 4); display.drawPixel(x + 8, y + 4);
        } else {
            display.setColor(Pal::MoonGlow); display.drawDisc(x + 4, y + 4, 3);
            display.setColor(Pal::TrimNight); display.drawDisc(x + 6, y + 2, 3);
        }
        display.resetPen(); return;
    }
    if (kind == pocketpal::WeatherKind::Fog) {
        display.setColor(Pal::Muted);
        for (int i = 1; i < 8; i += 3) display.drawHLine(x, y + i, 9);
        display.resetPen(); return;
    }
    display.setColor(kind == pocketpal::WeatherKind::Storm ? Pal::WaterDeep : Pal::Water);
    display.drawDisc(x + 3, y + 4, 2); display.drawDisc(x + 6, y + 4, 2); display.drawHLine(x + 1, y + 6, 7);
    if (kind == pocketpal::WeatherKind::Rain) {
        display.setColor(Pal::Water);
        display.drawLine(x + 2, y + 7, x + 1, y + 9); display.drawLine(x + 5, y + 7, x + 4, y + 9);
    } else if (kind == pocketpal::WeatherKind::Storm) {
        display.setColor(Pal::SunGold);
        display.drawLine(x + 5, y + 5, x + 3, y + 7); display.drawHLine(x + 3, y + 7, 4); display.drawLine(x + 6, y + 7, x + 4, y + 9);
    } else if (kind == pocketpal::WeatherKind::Snow) {
        display.setColor(Pal::Fur);
        display.drawPixel(x + 2, y + 8); display.drawPixel(x + 5, y + 7); display.drawPixel(x + 7, y + 8);
    }
    display.resetPen();
}

inline void fishIcon(int x, int y, unsigned kind, bool flip = false) {
    int d = flip ? -1 : 1;
    const uint8_t body = kind == 0 ? Pal::Water : (kind == 1 ? Pal::Carrot : Pal::Berry);
    display.setColor(Pal::Ink);
    display.drawRFrame(x - 7 - int(kind), y - 4, 15 + 2 * int(kind), 9, 4);
    display.setColor(body);
    display.drawRBox(x - 6 - int(kind), y - 3, 13 + 2 * int(kind), 7, 3);
    display.drawTriangle(x - d * 6, y, x - d * 11, y - 4, x - d * 11, y + 4);
    px(x + d * 4, y - 1, Pal::Fur);
    if (kind == 2) px(x, y - 1, Pal::SunGold);
    display.resetPen();
}

inline void plantIcon(int x, int y, unsigned stage, uint32_t now, int swayPx) {
    const uint8_t saved = display.activeColor();
    display.setColor(Pal::TrimDay);
    display.drawHLine(x - 8, y + 9, 17);
    display.setColor(Pal::Biscuit);
    display.drawHLine(x - 6, y + 11, 13);
    if (!stage) {
        display.setColor(Pal::SunGold);
        display.drawBox(x - 1, y + 5, 3, 3);
        display.setColor(saved);
        return;
    }
    int sway = int((now / 450) % 2) + swayPx / 2;
    display.setColor(Pal::LeafDark);
    display.drawVLine(x, y + 2 - int(stage) * 3, 7 + int(stage) * 3);
    display.setColor(Pal::Leaf);
    display.drawLine(x, y + 2, x - 5 - sway, y - 1);
    display.drawLine(x, y - 2, x + 5 - sway, y - 5);
    if (stage >= 3) {
        display.drawLine(x, y - 5, x - 5 - sway, y - 9);
        display.setColor(Pal::Carrot);
        display.drawTriangle(x - 4, y + 2, x + 4, y + 2, x, y + 9);
        px(x - 1, y + 4, Pal::SunGold);
    }
    display.setColor(saved);
}
