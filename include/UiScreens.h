#pragma once

#include "UiKit.h"

// Note: UiScreens.h is included after state/menu declarations in src/main.cpp.

inline void drawTileCard(int x, int y, int w, int h, const char* name, const char* sub, unsigned icon, bool on, bool drawBg = true) {
    int dx = 0, dy = 0;
    if (on && motionUiState() == MotionInputState::Ready && !motion.state().navigationAxisLocked()) {
        if (motionRig.roll() > 5.0f) dx = 1;
        else if (motionRig.roll() < -5.0f) dx = -1;
        if (motionRig.pitch() > 6.0f) dy = -1;
        else if (motionRig.pitch() < -6.0f) dy = 1;
    }
    if (!on) {
        display.setColor(Pal::Line); display.drawRBox(x + 1, y + 1, w, h, 2);
        display.setColor(Pal::Card); display.drawRBox(x, y, w, h, 2);
        display.setColor(Pal::TrimDay); display.drawRFrame(x, y, w, h, 2);
        display.setColor(Pal::Fur); display.drawHLine(x + 2, y + 1, w - 4);
    } else if (drawBg) {
        display.setColor(Pal::Ink); display.drawRBox(x, y, w, h, 2);
        display.setColor(Pal::Biscuit); display.drawHLine(x + 2, y + 1, w - 4);
    }
    drawIconBadge(icon, x + 4 + dx, y + 5 + dy, on);
    if (on) {
        unsigned width = uiEase(millis() - nav.changedAt, kSettleMs, w - 10);
        display.setColor(iconAccentColor(icon));
        display.drawBox(x + 5, y + h - 4, width, 2);
    }
    display.setFont(u8g2_font_7x13B_tr);
    display.setColor(on ? Pal::Fur : Pal::Ink);
    fitText(x + 23 + dx, y + 17 + dy, w - 26, name);
    display.setFont(u8g2_font_6x10_tf);
    display.setColor(on ? Pal::Biscuit : Pal::Muted);
    fitText(x + 5, y + h - 7, w - 10, sub);
    display.setPen(Pal::Ink, Pal::Fur);
}

inline void drawMotionLane(int x, int y, int w, bool live, float angle, float enter, float exit, bool locked) {
    const uint32_t now = millis();
    const int center = x + w / 2, half = (w - 8) / 2, cy = y + 5;
    const bool flash = live && motionRig.rippleActive(now, 180);
    if (flash) {
        display.setColor(Pal::Leaf); display.drawRBox(x + 1, y, w - 2, 11, 2);
        display.setColor(Pal::Ink); display.drawRFrame(x + 1, y, w - 2, 11, 2);
        display.setColor(Pal::Fur);
    } else {
        display.setColor(Pal::Card); display.drawRBox(x + 1, y, w - 2, 11, 2);
        display.setColor(Pal::TrimDay); display.drawRFrame(x + 1, y, w - 2, 11, 2);
    }
    display.setColor(flash ? Pal::Fur : Pal::Line);
    display.drawHLine(x + 4, cy, w - 8);
    display.setColor(flash ? Pal::Fur : Pal::Muted); display.drawVLine(center, y + 1, 9);
    if (!live) { display.drawFrame(center - 2, y + 3, 5, 5); display.setPen(Pal::Ink, Pal::Fur); return; }
    const int leftEnter = motionSliderX(-enter, center, half, 30.0f);
    const int rightEnter = motionSliderX(enter, center, half, 30.0f);
    const int leftExit = motionSliderX(-exit, center, half, 30.0f);
    const int rightExit = motionSliderX(exit, center, half, 30.0f);
    if (!flash) display.setColor(Pal::Carrot);
    display.drawVLine(leftEnter, y + 2, 7); display.drawVLine(rightEnter, y + 2, 7);
    if (!flash) display.setColor(Pal::Muted);
    display.drawPixel(leftExit, cy); display.drawPixel(rightExit, cy);
    int mark = motionSliderX(motionRig.roll(), center, half, 30.0f);
    if (mark < x + 4) mark = x + 4;
    if (mark > x + w - 5) mark = x + w - 5;
    const MotionCore& mc = motion.state();
    if (!locked && fabsf(angle) >= enter) {
        int span = (mark < center ? center - mark : mark - center) + 1;
        unsigned pct = motionHoldPercent(mc.stillFor(now), mc.settleWindow());
        int fill = int(unsigned(span) * pct / 100u);
        if (fill > 0) { if (!flash) display.setColor(Pal::Leaf); display.drawBox(mark < center ? center - fill : center, cy - 1, fill, 3); }
    }
    int dy = motionRig.pitch() > 8.0f ? -1 : (motionRig.pitch() < -8.0f ? 1 : 0);
    if (!flash) display.setColor(locked ? Pal::Carrot : Pal::Ink);
    if (locked) display.drawFrame(mark - 3, y + 2, 7, 7);
    else display.drawDisc(mark, cy + dy, 2);
    display.setPen(Pal::Ink, Pal::Fur);
}

inline void drawSetupQR() {
    constexpr uint8_t scale = 2, quiet = 3, x0 = 4, y0 = 24;
    const uint8_t side = (wifiQR.size + 2 * quiet) * scale;
    display.setColor(Pal::SoftCard); display.drawBox(0, 0, 160, 17);
    display.setColor(Pal::TrimDay); display.drawHLine(0, 17, 160);
    display.setColor(Pal::Fur); display.drawRBox(x0, y0, side, side, 2);
    display.setColor(Pal::Ink); display.drawRFrame(x0, y0, side, side, 2);
    for (uint8_t y = 0; y < wifiQR.size; y++)
        for (uint8_t x = 0; x < wifiQR.size; x++)
            if (qrcode_getModule(&wifiQR, x, y))
                display.drawBox(x0 + (x + quiet) * scale, y0 + (y + quiet) * scale, scale, scale);
    display.setFont(u8g2_font_6x10_tf);
    display.setColor(Pal::Carrot); display.drawStr(5, 12, "scan to join wi-fi");
    const int tx = x0 + side + 6;
    display.setColor(Pal::Ink); fitText(tx, 38, 158 - tx, apName.c_str());
    display.setColor(Pal::Muted); fitText(tx, 54, 158 - tx, "Phone Camera");
    fitText(tx, 68, 158 - tx, "tap: password");
    display.setColor(Pal::LeafDark); display.drawStr(5, 122, "then open 192.168.4.1");
    display.resetPen();
}

inline void drawFocusHome(uint32_t now) {
    display.clearBuffer(Pal::Paper);
    display.setColor(Pal::SoftCard); display.drawBox(0, 0, 160, 17); display.drawBox(0, 110, 160, 18);
    display.setColor(Pal::TrimDay); display.drawHLine(0, 17, 160); display.drawHLine(0, 110, 160);
    const uint32_t u = utcNow(), r = u && work.focusDeadline > u ? work.focusDeadline - u : 0, total = work.focusMinutes * 60;
    display.setFont(u8g2_font_6x10_tf);
    drawColorIcon(1, 3, 2);
    display.setColor(Pal::Ink); display.drawStr(17, 12, "focus");
    if (u && pet.zoneSet) {
        unsigned m = unsigned((int64_t(u) / 60 + pet.utcOffset + 1440) % 1440);
        char clk[8]; snprintf(clk, sizeof(clk), "%02u:%02u", m / 60, m % 60);
        display.setColor(Pal::Muted); rightText(155, 12, clk);
    }

    char t[16]; snprintf(t, sizeof(t), "%02lu:%02lu", (unsigned long)(r / 60), (unsigned long)(r % 60));
    display.setFont(u8g2_font_logisoso24_tn);
    display.setColor(Pal::Ink); display.drawStr(6, 54, u ? t : "--:--");

    display.setFont(u8g2_font_6x10_tf); display.setColor(Pal::Muted);
    if (!u) display.drawStr(6, 72, "syncing time");
    else if (focusTaskSlot >= 0 && focusTaskSlot < int(WORK_SLOTS) && work.tasks[focusTaskSlot].title[0])
        fitText(6, 72, 86, work.tasks[focusTaskSlot].title);
    else display.drawStr(6, 72, "reading together");

    unsigned elapsed = (u && total > r) ? unsigned(total - r) : 0u;
    teMeterColor(6, 82, 86, 10, elapsed, total ? total : 1u, Pal::Carrot);
    display.setFont(u8g2_font_5x7_tr);
    display.setColor(Pal::Muted);
    if (u && total) {
        char pct[16]; snprintf(pct, sizeof(pct), "%lu%% done", (unsigned long)(uint64_t(elapsed) * 100u / total));
        display.drawStr(6, 102, pct);
    }

    // Pixel-beveled cozy reading window with proportional 40x40 rabbit.
    drawRetroCard(98, 22, 56, 82, false);
    display.setColor(Pal::SkyDay); display.drawBox(102, 26, 48, 52);
    display.setColor(Pal::TrimDay); display.drawFrame(102, 26, 48, 52);
    if (((now / 480) % 3) != 0) drawBurrowSparkle(108, 33);
    drawSprite(life.frame(now), 106, 36 + life.sample(now).lift + breathOffset(now) + anticipationPx(life.previewAge(now)), life.facingLeft());
    display.setColor(Pal::RoseSoft); display.drawRBox(106, 85, 40, 12, 2);
    display.setColor(Pal::Ink); display.drawRFrame(106, 85, 40, 12, 2);
    display.setFont(u8g2_font_5x7_tr); display.setColor(Pal::Rose);
    display.drawStr(116, 94, "COZY");

    display.setFont(u8g2_font_6x10_tf);
    display.setColor(Pal::Muted); display.drawStr(5, 123, "hold pause");
    display.setColor(Pal::Ink); rightText(155, 123, "2x menu");
    display.resetPen();
}

inline void drawHomeHeader(uint32_t utc) {
    const uint32_t now = millis();
    const bool night = nightTime();
    display.setColor(night ? Pal::TrimNight : Pal::SoftCard); display.drawBox(0, 0, 160, 16);
    display.setColor(night ? Pal::Ink : Pal::TrimDay); display.drawHLine(0, 16, 160);
    const uint8_t fg = night ? Pal::Fur : Pal::Ink, sub = night ? Pal::MoonGlow : Pal::Muted;
    char clock[8] = "--:--";
    if (utc && pet.zoneSet) {
        unsigned min = unsigned((int64_t(utc) / 60 + pet.utcOffset + 1440) % 1440);
        snprintf(clock, sizeof(clock), "%02u:%02u", min / 60, min % 60);
    }
    display.setFont(u8g2_font_6x10_tf); int tx = 156 - display.getStrWidth(clock);
    display.setColor(fg); display.drawStr(tx, 12, clock); int left = tx - 5;
    const int nameMin = 52;
    if (weatherLocation.enabled) {
        char wx[20]; WeatherKind kind = WeatherKind::Clear; bool show = false;
        if (weather.fresh(utc)) {
            kind = weatherKind(weather.code); bool wet = kind == WeatherKind::Rain || kind == WeatherKind::Storm;
            if (wet && weather.rain <= 100) snprintf(wx, sizeof(wx), "%u%%", unsigned(weather.rain));
            else snprintf(wx, sizeof(wx), "%dC", int(weather.temp));
            show = true;
        } else snprintf(wx, sizeof(wx), "--");
        const int block = (show ? 12 : 0) + display.getStrWidth(wx);
        if (left - block >= nameMin) {
            left -= block;
            if (show) weatherIcon(left, 3, kind, weather.day);
            display.setColor(sub); display.drawStr(left + (show ? 12 : 0), 12, wx);
            left -= 5;
        }
    }
    if (WiFi.status() == WL_CONNECTED && left - 9 >= nameMin) {
        left -= 9; display.setColor(night ? Pal::LeafLight : Pal::Leaf);
        display.drawVLine(left + 1, 9, 3); display.drawVLine(left + 3, 7, 5); display.drawVLine(left + 5, 5, 7);
        left -= 3;
    }
    const MotionInputState mst = motionUiState();
    if ((mst == MotionInputState::Ready || mst == MotionInputState::Arming) && left - 19 >= nameMin) {
        left -= 19; const MotionCore& mc = motion.state(); const int mid = left + 8;
        const bool flash = mst == MotionInputState::Ready && motionRig.rippleActive(now, 200);
        if (flash) { display.setPen(Pal::Leaf, Pal::Fur); display.drawRBox(left, 3, 17, 10, 2); display.setDrawColor(0); }
        else { display.setColor(night ? Pal::WallNight : Pal::Card); display.drawRBox(left, 3, 17, 10, 2); display.setColor(night ? Pal::Line : Pal::TrimDay); display.drawRFrame(left, 3, 17, 10, 2); }
        if (mst == MotionInputState::Arming) {
            int scan = left + 2 + int((now / 90) % 13);
            display.setColor(Pal::Carrot); display.drawPixel(mid, 8); display.drawVLine(scan, 5, 6);
        } else {
            if (!flash) display.setColor(Pal::Muted);
            display.drawPixel(mid, 4); display.drawPixel(mid, 11);
            int mx = motionSliderX(motionRig.roll(), mid, 6, 28.0f);
            int my = 8 - (motionRig.pitch() > 8.0f ? 1 : (motionRig.pitch() < -8.0f ? -1 : 0));
            if (!flash) display.setColor(mc.navigationAxisLocked() ? Pal::Carrot : Pal::Leaf);
            if (fabsf(mc.rollAngle()) >= mc.enterThreshold() && !mc.navigationAxisLocked()) {
                int x0 = mx < mid ? mx : mid, w = (mx < mid ? mid - mx : mx - mid) + 1;
                display.drawHLine(x0, 8, w);
            }
            if (mc.navigationAxisLocked()) display.drawFrame(mx - 1, 6, 3, 5);
            else display.drawBox(mx - 1, my - 1, 3, 3);
            if (mc.isLifted()) { display.setColor(Pal::SunGold); display.drawPixel(left, 2); display.drawPixel(left + 16, 2); }
        }
    }
    char name[17]; snprintf(name, sizeof(name), "%s", pet.name);
    const int nameRoom = left - 6;
    while (name[0] && display.getStrWidth(name) > nameRoom) name[strlen(name) - 1] = 0;
    if (!name[0] && nameRoom >= 12) snprintf(name, sizeof(name), "..");
    display.setColor(fg); display.drawStr(5, 12, name);
    display.resetPen();
}

inline void drawBurrow(uint32_t now, bool night) {
    const uint8_t phase = uint8_t((now / 420) % 4);
    const int baseSway = phase == 1 ? 1 : phase == 3 ? -1 : 0;
    int sway = baseSway + motionRig.swayPx();
    if (sway < -3) sway = -3;
    if (sway > 3) sway = 3;
    const int skyDx = motionRig.skyDx(), skyDy = motionRig.skyDy(), roomDx = motionRig.roomDx();
    const bool twinkle = (now / 320) % 3 != 0;

    const uint8_t wall = night ? Pal::WallNight : Pal::WallDay;
    const uint8_t floorCol = night ? Pal::FloorNight : Pal::FloorDay;
    const uint8_t trim = night ? Pal::TrimNight : Pal::TrimDay;
    const uint8_t sky = night ? Pal::SkyNight : Pal::SkyDay;

    // Upper wall + cozy wood wainscoting + oak plank floor (y=17..109).
    display.setColor(wall); display.drawBox(0, 17, 160, 56);
    display.setColor(night ? Pal::Line : Pal::Biscuit);
    for (int px = 58; px < 114; px += 18) {
        display.drawPixel(px + roomDx, 26); display.drawPixel(px + 1 + roomDx, 27);
        display.drawPixel(px + 9 + roomDx, 42); display.drawPixel(px + 10 + roomDx, 43);
    }
    // Wood wainscoting band (y=73..90)
    display.setColor(trim); display.drawHLine(0, 72, 160);
    display.setColor(night ? Pal::TrimNight : Pal::Biscuit); display.drawBox(0, 73, 160, 18);
    display.setColor(night ? Pal::WallNight : Pal::PlankDay);
    for (int wx = 12; wx < 160; wx += 16) display.drawVLine(wx, 74, 16);
    display.setColor(trim); display.drawHLine(0, 91, 160);

    // Oak floor (y=92..109)
    display.setColor(floorCol); display.drawBox(0, 92, 160, 18);
    display.setColor(night ? Pal::TrimNight : Pal::PlankDay);
    for (int px = 22; px < 160; px += 28) display.drawVLine(px, 92, 18);
    display.drawHLine(0, 100, 160);

    // Woven rose rug centered under the 40x40 rabbit.
    display.setColor(trim); display.drawRBox(34, 88, 92, 16, 2);
    display.setColor(Pal::Rose); display.drawBox(36, 90, 88, 12);
    display.setColor(Pal::RoseSoft); display.drawHLine(38, 91, 84); display.drawHLine(38, 100, 84);
    display.setColor(Pal::Fur);
    for (int fx = 38; fx < 120; fx += 6) { display.drawPixel(fx, 89); display.drawPixel(fx, 102); }
    drawBurrowHeart(42, 92); drawBurrowHeart(110, 92);

    // Pixel-art sky window (x=6..50, y=21..61) with 2.5D parallax.
    display.setColor(trim); display.drawRBox(6, 21, 44, 40, 2);
    display.setColor(Pal::Card); display.drawBox(8, 23, 40, 36);
    display.setColor(sky); display.drawBox(11, 26, 34, 30);
    if (night) {
        display.setColor(Pal::MoonGlow); display.drawDisc(34 + skyDx, 33 + skyDy, 4);
        display.setColor(sky); display.drawDisc(36 + skyDx, 31 + skyDy, 4);
        display.setColor(Pal::MoonGlow);
        display.drawPixel(15 + skyDx, 31 + skyDy); display.drawPixel(20 + skyDx, 36 + skyDy);
        if (twinkle) drawBurrowSparkle(18 + skyDx, 43 + skyDy);
    } else {
        display.setColor(Pal::SunGold); display.drawDisc(34 + skyDx, 33 + skyDy, 4);
        display.setColor(Pal::Fur); display.drawRBox(14 + skyDx, 32 + skyDy, 10, 4, 1); display.drawBox(16 + skyDx, 30 + skyDy, 6, 2);
        display.setColor(Pal::LeafLight); display.drawTriangle(11, 55, 21 + skyDx / 2, 43 + skyDy, 31, 55);
        display.setColor(Pal::Leaf); display.drawTriangle(24, 55, 35 + skyDx / 2, 45 + skyDy, 44, 55);
        display.drawBox(11, 52, 34, 4);
    }
    display.setColor(trim); display.drawVLine(28, 26, 30); display.drawHLine(11, 41, 34);
    display.setColor(Pal::Rose); display.drawBox(8, 23, 4, 34); display.drawBox(44, 23, 4, 34);
    display.setColor(Pal::RoseSoft); display.drawBox(8, 23, 6, 5); display.drawBox(42, 23, 6, 5);
    display.setColor(trim); display.drawRFrame(6, 21, 44, 40, 2);

    // Framed keepsake on wall + potted plant on floor.
    display.setColor(trim); display.drawRBox(122 + roomDx, 21, 30, 24, 2);
    display.setColor(night ? Pal::SoftCard : Pal::Card); display.drawBox(125 + roomDx, 24, 24, 18);
    drawBurrowHeart(134 + roomDx, 28);
    display.setColor(Pal::Leaf); display.drawHLine(129 + roomDx, 38, 16);

    // Potted plant (x=8..28, y=62..94)
    display.setColor(Pal::LeafDark);
    display.drawLine(17, 81, 17 + sway, 68); display.drawLine(17 + sway, 75, 11 + sway, 69); display.drawLine(17 + sway, 73, 24 + sway, 67);
    display.setColor(Pal::Leaf); display.drawDisc(11 + sway, 69, 3); display.drawDisc(24 + sway, 67, 3); display.drawDisc(17 + sway, 66, 3);
    display.setColor(Pal::Carrot); display.drawPixel(18 + sway, 62);
    display.setColor(Pal::Terracotta); display.drawRBox(9, 81, 17, 11, 2);
    display.setColor(trim); display.drawRFrame(9, 81, 17, 11, 2);
    display.setColor(Pal::Biscuit); display.drawHLine(11, 84, 13);

    // Cozy rose bed & carrot plushie on right.
    display.setColor(trim); display.drawRBox(122, 74, 34, 18, 2);
    display.setColor(Pal::Rose); display.drawBox(125, 77, 28, 12);
    display.setColor(Pal::Fur); display.drawRBox(126, 77, 10, 6, 1);
    display.setColor(Pal::RoseSoft); display.drawHLine(138, 84, 13);
    const int toyBob = phase == 0 ? 1 : 0;
    display.setColor(Pal::Carrot); display.drawTriangle(109, 87 - toyBob, 115, 87 - toyBob, 112, 81 - toyBob);
    display.setColor(Pal::Leaf); display.drawPixel(111, 80 - toyBob); display.drawPixel(113, 80 - toyBob);

    // Shop unlocks & crafted decorations.
    if (work.equipped & 1) {
        display.setColor(trim); display.drawVLine(114, 66, 14); display.drawHLine(109, 80, 11);
        display.setColor(Pal::SunGold); display.drawTriangle(107, 66, 121, 66, 114, 54);
        display.setColor(Pal::MoonGlow); display.drawHLine(111, 64, 6);
    }
    if (work.equipped & 2) {
        display.setColor(trim); display.drawBox(120, 21, 34, 26);
        display.setColor(night ? Pal::WallNight : Pal::SoftCard); display.drawBox(122, 23, 30, 22);
        const uint8_t books[4] = {Pal::Terracotta, Pal::Leaf, Pal::Rose, Pal::Water};
        for (int bx = 124, bi = 0; bx < 149; bx += 6, ++bi) { display.setColor(books[bi & 3]); display.drawBox(bx, 27, 5, 16); }
    }
    if (work.equipped & 4) {
        display.setColor(Pal::Blush); display.drawDisc(20 + sway, 68, 2);
        display.setColor(Pal::SunGold); display.drawDisc(10 + sway, 72, 2);
    }
    if (adventure.placed & 1) {
        display.setColor(Pal::Leaf); display.drawCircle(58 + roomDx, 29, 6);
        drawBurrowHeart(55 + roomDx, 27);
    }
    if (adventure.placed & 2) {
        display.setColor(Pal::Biscuit); display.drawBox(29, 80, 16, 4);
        display.setColor(trim); display.drawFrame(29, 80, 16, 4); display.drawVLine(32, 84, 9); display.drawVLine(41, 84, 9);
    }
    if (adventure.placed & 4) {
        display.setColor(trim); display.drawHLine(100, 21, 15);
        display.setColor(Pal::Muted);
        display.drawLine(103, 22, 103 + sway, 30); display.drawLine(108, 22, 108 + sway, 32); display.drawLine(113, 22, 113 + sway / 2, 28);
        display.setColor(Pal::SunGold); display.drawDisc(103 + sway, 32, 1); display.drawDisc(108 + sway, 34, 1);
    }
    if (twinkle) {
        display.setColor(night ? Pal::MoonGlow : Pal::Rose);
        drawBurrowSparkle(54 + skyDx, 52); drawBurrowSparkle(112 - skyDx, 46);
    }
    display.resetPen();
}

inline void drawProductivityFooter(uint32_t now, bool away) {
    display.setColor(Pal::SoftCard); display.drawBox(0, 111, 160, 17);
    display.setColor(Pal::TrimDay); display.drawHLine(0, 110, 160);
    display.setFont(u8g2_font_6x10_tf);
    if (reminderId >= 0 && !work.focusDeadline) {
        display.setColor(Pal::RoseSoft); display.drawBox(0, 111, 160, 17);
        display.setColor(Pal::RedAlert); display.drawRBox(4, 113, 24, 12, 2);
        display.setFont(u8g2_font_5x7_tr); display.setColor(Pal::Fur); display.drawStr(7, 122, "DUE");
        display.setFont(u8g2_font_6x10_tf);
        char title[25]; snprintf(title, sizeof(title), "%.20s", reminderText);
        display.setColor(Pal::Ink); fitText(32, 123, 106, title);
        display.setColor(Pal::Carrot); rightText(155, 123, "2x");
        display.resetPen(); return;
    }
    if (work.focusDeadline) {
        uint32_t t = utcNow(), remain = t && work.focusDeadline > t ? work.focusDeadline - t : 0;
        char timer[28]; if (!t) snprintf(timer, sizeof(timer), "focus - no clock"); else snprintf(timer, sizeof(timer), "focus %02lu:%02lu", (unsigned long)(remain / 60), (unsigned long)(remain % 60));
        display.setColor(Pal::Carrot); display.drawStr(5, 123, timer); display.resetPen(); return;
    }
    if (work.focusPaused) { display.setColor(Pal::Carrot); fitText(5, 123, 150, "focus paused - hold"); display.resetPen(); return; }
    if (adventure.ready(utcNow())) { display.setColor(Pal::LeafDark); display.drawStr(5, 123, "loot ready!"); display.setColor(Pal::Ink); rightText(155, 123, "2x menu"); display.resetPen(); return; }
    if (away) {
        uint32_t u = utcNow(); char trip[28];
        if (u && adventure.deadline > u) snprintf(trip, sizeof(trip), "away %lu min", (unsigned long)((adventure.deadline - u + 59) / 60));
        else snprintf(trip, sizeof(trip), "returning");
        display.setColor(Pal::WaterDeep); display.drawStr(5, 123, trip); display.resetPen(); return;
    }
    const unsigned due = todayWorkTotal(), done = todayWorkDone();
    char count[10]; snprintf(count, sizeof(count), "%u/%u", done, due);
    static uint32_t lastDone = 0, lastDue = 0, tickAt = 0;
    if (done != lastDone || due != lastDue) { lastDone = done; lastDue = due; tickAt = now; }
    const int tick = uint32_t(now - tickAt) < kSettleMs ? -1 : 0;
    display.setColor(due && done >= due ? Pal::LeafDark : Pal::Muted);
    rightText(155, 123 + tick, count);
    const int textRoom = 155 - display.getStrWidth(count) - 10;
    char line[32]; bool found = false;
    for (unsigned i = 0; i < WORK_SLOTS; i++) if (work.tasks[i].title[0] && !work.tasks[i].done) {
        snprintf(line, sizeof(line), "> %.20s", work.tasks[i].title); found = true; break;
    }
    if (!found) for (unsigned i = 0; i < WORK_SLOTS; i++) if (work.day && work.habits[i].title[0] && scheduled(work.habits[i], work.day) && work.habits[i].progress < work.habits[i].target) {
        snprintf(line, sizeof(line), "> %.20s", work.habits[i].title); found = true; break;
    }
    if (!found) snprintf(line, sizeof(line), due ? "all done!" : "2x menu");
    display.setColor(found ? Pal::Ink : (due ? Pal::LeafDark : Pal::Muted));
    fitText(5, 123, textRoom, line);
    display.resetPen();
}

inline void drawHabitat(uint32_t now) {
    const bool night = nightTime();
    const bool away = adventure.active() && !adventure.ready(utcNow()) && !work.focusDeadline;
    if (work.focusDeadline) { drawFocusHome(now); return; }
    if (away) {
        if (adventure.destination == 0) {
            display.setColor(Pal::SkyDay); display.drawBox(0, 17, 160, 76);
            display.setColor(Pal::LeafLight); display.drawBox(0, 93, 160, 17);
            for (int x = 8; x < 160; x += 24) {
                display.setColor(Pal::Leaf); display.drawVLine(x, 83, 18);
                display.setColor(Pal::SunGold); display.drawDisc(x, 79, 4);
                display.setColor(Pal::Carrot); display.drawPixel(x, 79);
            }
        } else if (adventure.destination == 1) {
            display.setColor(Pal::SkyDay); display.drawBox(0, 17, 160, 74);
            display.setColor(Pal::Leaf); display.drawBox(0, 91, 160, 19);
            for (int x = 12; x < 160; x += 34) {
                display.setColor(Pal::TrimDay); display.drawBox(x - 2, 70, 4, 25);
                display.setColor(Pal::LeafDark); display.drawTriangle(x - 12, 72, x, 28, x + 12, 72);
            }
        } else {
            display.setColor(Pal::SkyNight); display.drawBox(0, 17, 160, 52);
            display.setColor(Pal::WaterDeep); display.drawBox(0, 69, 160, 41);
            display.setColor(Pal::MoonGlow); display.drawDisc(136, 33, 8);
            display.setColor(Pal::WaterSoft);
            for (int y = 75; y < 105; y += 8) for (int x = 4 + (y % 3) * 7; x < 156; x += 26) display.drawHLine(x, y, 14);
        }
    } else drawBurrow(now, night);

    // Proportional 40x40 rabbit sitting naturally on the burrow rug/floor.
    int rx = 14 + (life.position(now) * 92) / 88;
    if (rx < 6) rx = 6;
    if (rx > 114) rx = 114;
    MotionSample sample = life.sample(now);
    if (sample.lift < 0) {
        int w = 22 + sample.lift; if (w < 8) w = 8;
        display.setColor(Pal::PlankDay); display.drawHLine(rx + 20 - w / 2, 95, w);
    }
    const int ry = 55 + sample.lift + breathOffset(now) + anticipationPx(life.previewAge(now));
    drawSprite(sample.frame, rx, ry, life.facingLeft());
    drawHomeHeader(utcNow());

    display.setFont(u8g2_font_6x10_tf);
    if (life.animation() == Clip::Sleep || life.animation() == Clip::Dream || life.animation() == Clip::SleepSigh) {
        uint32_t t = life.phase(now); int dy = int(t / 500);
        display.setColor(night ? Pal::MoonGlow : Pal::Berry);
        display.drawStr(rx + 29, 60 - dy, "z"); display.drawStr(rx + 36, 52 - dy, "Z");
    }
    if (life.activity() == Activity::Cuddle) drawBurrowHeart(rx + 28, 50);
    if (life.activity() == Activity::Curious) { display.setColor(Pal::Carrot); display.setFont(u8g2_font_7x13B_tr); display.drawStr(rx + 34, 54, "?"); }

    const MotionCore& mc = motion.state();
    if (motionRig.rippleActive(now, 420)) {
        const MotionEvent ev = motionRig.lastEvent();
        if (ev == MotionEvent::Tap || ev == MotionEvent::DoubleTap || ev == MotionEvent::Pickup || ev == MotionEvent::Shake) {
            const int r = motionRig.rippleRadius(now, 18, 420), cx = rx + 20, cy = ry + 18, diag = (r * 7) / 10;
            display.setColor(Pal::SunGold);
            display.drawDisc(cx - r, cy, 1); display.drawDisc(cx + r, cy, 1); display.drawDisc(cx, cy - r / 2 - 2, 1);
            display.drawDisc(cx - diag, cy - diag / 2, 1); display.drawDisc(cx + diag, cy - diag / 2, 1);
        }
    }
    display.setFont(u8g2_font_6x10_tf);
    if (motion.available() && motionSettings.enabled && mc.isFlipped()) {
        display.setColor(Pal::Berry); display.drawRBox(42, 22, 76, 15, 3);
        display.setColor(Pal::Fur); display.drawStr(49, 33, "zZ Resting");
    } else if (motionUiState() == MotionInputState::Ready && !mc.navigationAxisLocked()) {
        const unsigned tension = motionTensionPercent(mc.rollAngle(), mc.pitchAngle(), mc.enterThreshold());
        const MotionDominantDir dir = motionDominantDir(mc.rollAngle(), mc.pitchAngle(), mc.enterThreshold() * 0.48f);
        if (dir != MotionDominantDir::None && tension >= 48) {
            const bool hot = fabsf(mc.rollAngle()) >= mc.enterThreshold() || fabsf(mc.pitchAngle()) >= mc.enterThreshold();
            const unsigned dwell = hot ? motionHoldPercent(mc.stillFor(now), mc.settleWindow()) : 0u;
            int slide = 10 + int((tension - 48u) * 46u / 52u);
            if (slide > 56) slide = 56;
            if (dir == MotionDominantDir::Right) {
                int px = 160 - slide;
                display.setColor(Pal::Card); display.drawRBox(px, 46, slide + 4, 20, 3);
                display.setColor(Pal::Carrot); display.drawRFrame(px, 46, slide + 4, 20, 3);
                if (dwell) { int h = int(14u * dwell / 100u); if (h) display.drawBox(px + 3, 63 - h, 3, h); }
                display.setColor(Pal::Ink); fitText(px + 8, 59, slide - 8, work.focusPaused ? "resume>" : "focus>");
            } else if (dir == MotionDominantDir::Left) {
                display.setColor(Pal::Card); display.drawRBox(-4, 46, slide + 4, 20, 3);
                display.setColor(Pal::Leaf); display.drawRFrame(-4, 46, slide + 4, 20, 3);
                if (dwell) { int h = int(14u * dwell / 100u); if (h) display.drawBox(slide - 6, 63 - h, 3, h); }
                display.setColor(Pal::Ink); fitText(3, 59, slide - 8, "<Tasks");
            } else if (dir == MotionDominantDir::Forward) {
                int h = 8 + int((tension - 48u) * 10u / 52u);
                if (h > 18) h = 18;
                display.setColor(Pal::Card); display.drawRBox(45, 16, 70, h + 3, 3);
                display.setColor(reminderId >= 0 ? Pal::RedAlert : Pal::Water); display.drawRFrame(45, 16, 70, h + 3, 3);
                if (dwell) { int w = int(62u * dwell / 100u); if (w) display.drawHLine(49, 17 + h, w); }
                display.setColor(Pal::Ink); if (h >= 14) display.drawStr(54, 30, reminderId >= 0 ? "v Due" : "v Today");
            }
        }
    }
    drawProductivityFooter(now, away);
}

inline void drawChecklist(uint32_t now, unsigned count) {
    const bool habits = nav.page == Page::Habits;
    const int sx = menuAnim.slideX();
    if (!count) {
        drawRetroCard(6 + sx, 30, 48, 48, false);
        thumbnail(Clip::Loaf, now, 10 + sx, 34 + menuAnim.hopY());
        if (((now / 420) % 3) != 0) drawBurrowSparkle(50 + sx, 32);
        display.setFont(u8g2_font_7x13B_tr);
        display.setColor(Pal::Ink); display.drawStr(60 + sx, 46, habits ? "no habits" : "no tasks");
        display.setFont(u8g2_font_6x10_tf);
        display.setColor(Pal::LeafDark); display.drawStr(60 + sx, 62, "all clear!");
        display.setColor(Pal::Muted); display.drawStr(60 + sx, 76, "add in web app");
        display.setPen(Pal::Ink, Pal::Fur);
        return;
    }
    unsigned first = windowStart(nav.index, count), selected = listSlot(nav.page, nav.index);
    bool clock = work.today(localDay());
    unsigned total = 0, done = 0;
    for (unsigned i = 0; i < count; i++) {
        unsigned slot = listSlot(nav.page, i);
        CheckState s = checklistState(work, habits, slot);
        if (s != CheckState::OffDay) ++total;
        if (s == CheckState::Done) ++done;
    }
    char n[24]; snprintf(n, sizeof(n), "%u/%u done", done, total);
    display.setColor(Pal::SoftCard); display.drawBox(80, 0, 78, 16);
    display.setFont(u8g2_font_6x10_tf);
    display.setColor(total && done >= total ? Pal::LeafDark : Pal::Muted); rightText(155, 12, n);

    const int rowW = count > 3 ? 150 : 154;
    for (unsigned i = first; i < count && i < first + 3; i++) {
        int y = 20 + int(i - first) * 22;
        if (i != nav.index) drawRetroCard(3, y, rowW, 20, false);
    }
    int pillY = menuAnim.y();
    if (pillY < 20) pillY = 20;
    if (pillY > 64) pillY = 64;
    drawRetroCard(3, pillY, rowW, 20, true, habits ? Pal::Leaf : Pal::Carrot);

    for (unsigned i = first; i < count && i < first + 3; i++) {
        unsigned slot = listSlot(nav.page, i); bool on = i == nav.index; int y = 20 + int(i - first) * 22;
        const CheckState state = checklistState(work, habits, slot);
        const bool fb = workFeedback.page == nav.page && workFeedback.slot == slot && now - workFeedback.at < 480;
        unsigned stage = state == CheckState::Done && fb && workFeedback.completed ? uiEase(now - workFeedback.at, kCheckMs, 6) : 6;
        checkIcon(8 + sx, y + 3, state, stage);
        if (fb && workFeedback.completed) drawBurrowSparkle(rowW - 8, y + 9);
        display.setColor(on ? Pal::Fur : Pal::Ink);
        display.setFont(u8g2_font_6x10_tf);
        const char* title = habits ? work.habits[slot].title : work.tasks[slot].title;
        if (habits && state != CheckState::OffDay && work.habits[slot].kind != 0) {
            const Habit& h = work.habits[slot]; snprintf(n, sizeof(n), "%lu/%lu", (unsigned long)h.progress, (unsigned long)h.target);
            int nx = rowW - 2 - display.getStrWidth(n);
            fitText(26 + sx, y + 13, nx - 29, title);
            display.setColor(on ? Pal::Biscuit : Pal::Muted);
            rightText(rowW - 2, y + 13, n);
        } else {
            fitText(26 + sx, y + 13, rowW - 32, title);
        }
    }
    if (count > 3) {
        display.setColor(Pal::Line);
        for (int py = 22; py <= 82; py += 4) display.drawPixel(156, py);
        int thumbY = 20 + int(56.0f * (menuAnim.slot() / (count > 1 ? float(count - 1) : 1.0f)) + 0.5f);
        if (thumbY < 20) thumbY = 20;
        if (thumbY > 76) thumbY = 76;
        display.setColor(Pal::Carrot); display.drawRBox(155, thumbY, 3, 9, 1);
    }
    const CheckState state = checklistState(work, habits, selected);
    display.setColor(Pal::TrimDay); display.drawHLine(0, 88, 160);
    display.setFont(u8g2_font_6x10_tf);
    if (!clock) { display.setColor(Pal::Muted); display.drawStr(5, 102, "waiting for clock"); display.setPen(Pal::Ink, Pal::Fur); return; }
    if (habits) {
        const Habit& h = work.habits[selected];
        if (state == CheckState::OffDay) { display.setColor(Pal::Muted); display.drawStr(5, 102, "rest day - relax"); display.setPen(Pal::Ink, Pal::Fur); return; }
        unsigned pixels = meterPixels(66, h.progress, h.target);
        if (workFeedback.page == nav.page && workFeedback.slot == selected && workFeedback.to == h.progress && now - workFeedback.at < 320)
            pixels = uiTween(meterPixels(66, workFeedback.from, h.target), pixels, now - workFeedback.at, 320);
        teMeterColor(4, 93, 68, 9, pixels, 66, state == CheckState::Done ? Pal::Leaf : Pal::Carrot);
        if (h.streak > 0) {
            snprintf(n, sizeof(n), "*%lud", (unsigned long)h.streak);
            display.setColor(Pal::Carrot); display.drawStr(76, 102, n);
        }
        display.setColor(state == CheckState::Done ? Pal::LeafDark : Pal::Ink);
        if (state == CheckState::Done) rightText(155, 102, "done");
        else rightText(155, 102, h.kind == 2 ? "2x +1m" : h.kind == 1 ? "2x +1" : "2x done");
    } else {
        if (state == CheckState::Done) {
            drawBurrowHeart(5, 95);
            display.setColor(Pal::LeafDark); display.drawStr(16, 102, "completed");
        } else {
            display.setColor(Pal::Ink); display.drawStr(5, 102, "2x finish");
            display.setColor(Pal::Muted); rightText(155, 102, "fwd peek");
        }
    }
    display.setPen(Pal::Ink, Pal::Fur);
}

inline void drawGarden(uint32_t now) {
    uint32_t u = utcNow(); char b[36]; unsigned sel = nav.index < 4 ? nav.index : 0;
    const int xs[] = {4, 43, 82, 121}, ws[] = {36, 36, 36, 35};
    for (unsigned i = 0; i < 4; i++) if (i != sel) drawRetroCard(xs[i], 23, ws[i], 52, false);
    int boxX = menuAnim.x();
    if (boxX < 4) boxX = 4;
    if (boxX > 121) boxX = 121;
    drawRetroCard(boxX, 23, ws[sel], 52, true, Pal::Leaf);
    for (unsigned i = 0; i < PLOTS; i++) {
        const Plot& p = adventure.plots[i]; int x = xs[i];
        unsigned stage = !p.deadline ? 0 : u && u >= p.deadline ? 3 : u && p.deadline - u < 300 ? 2 : 1;
        plantIcon(x + 18, 46, stage, now, motionRig.swayPx());
        if (stage == 3 && ((now / 360 + i) % 2) == 0) drawBurrowSparkle(x + 29, 29);
    }
    drawColorIcon(13, 132, 31 + menuAnim.hopY());
    snprintf(b, sizeof(b), "x%u", unsigned(adventure.carrots));
    display.setFont(u8g2_font_6x10_tf);
    display.setColor(sel == 3 ? Pal::Fur : Pal::Ink);
    fitText(125, 65, 30, b);
    drawRetroCard(4, 82, 152, 22, false);
    display.setColor(Pal::Ink);
    if (sel == 3) snprintf(b, sizeof(b), "%s", adventure.carrots ? "2x feed bunny carrot" : "Basket empty");
    else {
        const Plot& p = adventure.plots[sel];
        if (!p.deadline) snprintf(b, sizeof(b), "2x plant (%u seeds)", unsigned(adventure.items[1]));
        else if (!u) snprintf(b, sizeof(b), "Syncing time");
        else if (u >= p.deadline) { display.setColor(Pal::Carrot); snprintf(b, sizeof(b), "2x harvest carrots!"); }
        else { if (!p.watered) display.setColor(Pal::WaterDeep); snprintf(b, sizeof(b), "%lu min | %s", (unsigned long)((p.deadline - u + 59) / 60), p.watered ? "Watered" : "2x water"); }
    }
    centerLine(96, b);
    display.setPen(Pal::Ink, Pal::Fur);
}

inline void drawLake(uint32_t now, bool tank) {
    char b[32]; uint32_t u = utcNow();
    const int waveShift = motionRig.skyDx() * 2;
    if (tank) {
        display.setColor(Pal::WaterSoft); display.drawRBox(4, 21, 152, 85, 3);
        display.setColor(Pal::Biscuit); display.drawBox(6, 93, 148, 11);
        display.setColor(Pal::Ink); display.drawRFrame(4, 21, 152, 85, 3);
        display.setFont(u8g2_font_6x10_tf);
        for (unsigned i = 0; i < FISH; i++) {
            int x = 28 + int(i) * 52 + waveShift, y = 48 + int((now / 220 + i * 3) % 7);
            if (adventure.fish[i]) {
                fishIcon(x, y, i, (now / 3200 + i) % 2);
                int bx = x + 8, by = 26 + int((now / 180 + i * 5) % 14);
                display.setColor(Pal::Fur); display.drawCircle(bx, by, 1);
            } else { display.setColor(Pal::Muted); display.drawStr(x - 3, y + 3, "-"); }
            display.setColor(Pal::Ink);
            snprintf(b, sizeof(b), "x%u", unsigned(adventure.fish[i])); fitText(x - 9, 102, 32, b);
        }
        display.setPen(Pal::Ink, Pal::Fur);
        return;
    }
    display.setColor(Pal::SkyDay); display.drawBox(0, 17, 160, 45);
    display.setColor(Pal::LeafLight); display.drawBox(0, 56, 44, 10);
    display.setColor(Pal::WaterSoft); display.drawBox(0, 62, 160, 24);
    display.setColor(Pal::Water);
    for (int x = 2; x < 156; x += 20) display.drawHLine(x + int((now / 240) % 5) + waveShift, 68, 12);
    for (int x = 10; x < 156; x += 24) display.drawHLine(x + int((now / 300) % 4) + waveShift, 77, 10);
    thumbnail(Clip::Loaf, now, 6, 22 + menuAnim.hopY());
    const int tipX = 84 + motionRig.swayPx(), tipY = 28;
    display.setColor(Pal::TrimDay); display.drawLine(32, 52, tipX, tipY);
    const bool ready = u && adventure.fishingDeadline && u >= adventure.fishingDeadline;
    const int bobX = tipX + waveShift, bobY = 60 + int((now / (ready ? 110 : 350)) % 3);
    display.setColor(Pal::Muted); display.drawLine(tipX, tipY, bobX, bobY);
    display.setColor(Pal::RedAlert); display.drawRBox(bobX - 3, bobY, 6, 5, 1);
    display.setFont(u8g2_font_6x10_tf);
    if (ready) {
        int rip = 5 + int((now / 120) % 7);
        display.setColor(Pal::Fur); display.drawCircle(bobX, bobY + 3, rip);
        display.setColor(Pal::RedAlert); display.drawRBox(98, 26, 56, 17, 2);
        display.setColor(Pal::Ink); display.drawRFrame(98, 26, 56, 17, 2);
        display.setColor(Pal::Fur); display.drawStr(110, 38, "BITE!");
    } else if (adventure.fishingDeadline) {
        snprintf(b, sizeof(b), "%lu s", (unsigned long)(u && adventure.fishingDeadline > u ? adventure.fishingDeadline - u : 0));
        drawRetroCard(98, 26, 56, 17, false);
        display.setColor(Pal::Ink); display.drawStr(106, 38, u ? b : "sync");
    }
    drawRetroCard(4, 88, 152, 18, false);
    display.setColor(ready ? Pal::RedAlert : Pal::Ink);
    centerLine(100, ready ? "2x reel it in!" : adventure.fishingDeadline ? "Shh... waiting" : "2x cast your line");
    display.setPen(Pal::Ink, Pal::Fur);
}

inline void drawMemory(uint32_t now) {
    const unsigned phase = adventure.gamePhase; char b[32];
    display.setFont(u8g2_font_6x10_tf);
    if (phase == 1 || phase == 2) {
        display.setColor(Pal::Muted);
        display.drawStr(6, 32, phase == 1 ? "memorize clovers" : "repeat pattern");
        for (unsigned i = 0; i < 3; i++) {
            int x = 10 + int(i) * 48; bool on = phase == 2 && nav.index == i;
            if (!on) drawRetroCard(x, 40, 44, 40, false);
        }
        if (phase == 2 && nav.index < 3) {
            int gx = menuAnim.x();
            if (gx < 10) gx = 10;
            if (gx > 106) gx = 106;
            drawRetroCard(gx, 40, 44, 40, true, Pal::Carrot);
        }
        for (unsigned i = 0; i < 3; i++) {
            int x = 10 + int(i) * 48; bool on = phase == 2 && nav.index == i;
            drawColorIcon(phase == 1 ? (adventure.symbol(i) == 0 ? 0 : adventure.symbol(i) == 1 ? 13 : 16) : (i == 0 ? 0 : i == 1 ? 13 : 16), x + 16, 54 + (on ? menuAnim.hopY() : 0));
        }
        display.setColor(Pal::Ink);
        if (phase == 1) centerLine(98, "Fwd or 2x when ready");
        else { snprintf(b, sizeof(b), "step %u/3 %s", unsigned(adventure.gameIndex) + 1, nav.index == 3 ? "[Reset]" : "2x pick"); centerLine(98, b); }
        display.setPen(Pal::Ink, Pal::Fur);
        return;
    }
    drawRetroCard(6, 26, 48, 48, false);
    thumbnail(phase == 3 ? Clip::Happy : phase == 4 ? Clip::Curious : Clip::Idle, now, 10, 30 + menuAnim.hopY());
    if (phase == 3 && ((now / 300) % 2) == 0) drawBurrowSparkle(50, 26);
    display.setFont(u8g2_font_7x13B_tr);
    display.setColor(phase == 3 ? Pal::LeafDark : (phase == 4 ? Pal::RedAlert : Pal::Ink));
    fitText(60, 42, 96, phase == 3 ? "pattern clear" : phase == 4 ? "almost - retry?" : "clover memory");
    display.setFont(u8g2_font_6x10_tf);
    display.setColor(Pal::Muted);
    snprintf(b, sizeof(b), "wins %u/3", unsigned(adventure.gameDay == work.day ? adventure.gameWins : 0)); fitText(60, 58, 96, b);
    display.setColor(Pal::Carrot); display.drawStr(60, 76, "2x or Fwd to play");
    display.setPen(Pal::Ink, Pal::Fur);
}

inline void drawTodayOverview(uint32_t now) {
    const unsigned tCount = todayTaskCount(), tDone = todayTaskDone();
    const unsigned hCount = todayHabitCount(), hDone = todayHabitDone();
    const unsigned total = tCount + hCount, done = tDone + hDone;
    const unsigned pct = total ? (done >= total ? 100u : (done * 100u) / total) : 100u;
    const unsigned sel = nav.index < 4 ? nav.index : 0;
    const int sx = menuAnim.slideX();

    char hdr[20];
    if (total) snprintf(hdr, sizeof(hdr), "%u/%u done", done, total);
    else snprintf(hdr, sizeof(hdr), "free day");
    display.setColor(Pal::SoftCard); display.drawBox(88, 0, 70, 16);
    display.setFont(u8g2_font_6x10_tf);
    display.setColor(total && done >= total ? Pal::LeafDark : Pal::Muted);
    rightText(155, 12, hdr);

    drawRetroCard(4, 22, 46, 46, false);
    Clip moodClip = Clip::Idle;
    if (work.focusDeadline) moodClip = Clip::Read;
    else if (work.focusPaused || reminderId >= 0) moodClip = Clip::Listen;
    else if (total && done >= total) moodClip = Clip::Happy;
    else if (sel == 0) moodClip = Clip::Read;
    else if (sel == 3) moodClip = Clip::HappySway;
    thumbnail(moodClip, now, 7 + sx, 25 + menuAnim.hopY());
    if (total && done >= total && ((now / 360) % 3) != 0) drawBurrowHeart(41, 23);

    teMeterColor(55, 24, 72, 10, done, total ? total : 1, (total && done >= total) ? Pal::Leaf : Pal::Carrot);
    char pStr[8]; snprintf(pStr, sizeof(pStr), "%u%%", pct);
    display.setFont(u8g2_font_6x10_tf);
    display.setColor(pct >= 100 ? Pal::LeafDark : Pal::Ink);
    rightText(155, 33, pStr);

    char line[32]; uint8_t row2Col = Pal::Ink;
    if (reminderId >= 0 && !work.focusDeadline) {
        snprintf(line, sizeof(line), "! %.18s", reminderText); row2Col = Pal::RedAlert;
    } else if (work.focusDeadline) {
        uint32_t u = utcNow(), rem = u && work.focusDeadline > u ? work.focusDeadline - u : 0;
        snprintf(line, sizeof(line), "Focus %lu:%02lu", (unsigned long)(rem / 60), (unsigned long)(rem % 60)); row2Col = Pal::Carrot;
    } else if (work.focusPaused) {
        snprintf(line, sizeof(line), "Paused (%lum)", (unsigned long)((work.focusPaused + 59) / 60)); row2Col = Pal::Carrot;
    } else {
        bool found = false;
        for (unsigned i = 0; i < WORK_SLOTS; i++) if (work.tasks[i].title[0] && !work.tasks[i].done) {
            snprintf(line, sizeof(line), "Next: %.15s", work.tasks[i].title); found = true; break;
        }
        if (!found) for (unsigned i = 0; i < WORK_SLOTS; i++) if (work.habits[i].title[0] && scheduled(work.habits[i], work.day) && work.habits[i].progress < work.habits[i].target) {
            snprintf(line, sizeof(line), "> %.15s", work.habits[i].title); found = true; break;
        }
        if (!found) { snprintf(line, sizeof(line), total ? "all done!" : "clear day"); row2Col = Pal::LeafDark; }
    }
    display.setColor(row2Col); fitText(55, 49, 101, line);

    if (sel == 0) snprintf(line, sizeof(line), work.focusPaused ? "resume reading" : work.focusDeadline ? "reading active" : "read 25m");
    else if (sel == 1) snprintf(line, sizeof(line), "habits %u/%u", hDone, hCount);
    else if (sel == 2) snprintf(line, sizeof(line), "tasks %u/%u", tDone, tCount);
    else if (work.questClaimed) snprintf(line, sizeof(line), "week %u/5 (+100c)", unsigned(work.weeklyDays));
    else snprintf(line, sizeof(line), "quest %u/%u (+40c)", work.done(), work.due());
    display.setColor(Pal::Muted); fitText(55, 64, 101, line);

    int dx[4], dw[4];
    teAccordionDock4_160(menuAnim.slot(), dx, dw);
    const char* tabNames[] = {"Focus", "Habits", "Tasks", "Quests"};
    const unsigned tabIcons[] = {1, 2, 3, 4};
    for (unsigned i = 0; i < 4; i++) {
        const bool on = (i == sel);
        if (on) {
            display.setColor(Pal::Ink); display.drawRBox(dx[i], 75, dw[i], 28, 2);
            display.setColor(iconAccentColor(tabIcons[i])); display.drawBox(dx[i] + 4, 100, dw[i] - 8, 2);
        } else {
            display.setColor(Pal::Line); display.drawRBox(dx[i] + 1, 76, dw[i], 28, 2);
            display.setColor(Pal::Card); display.drawRBox(dx[i], 75, dw[i], 28, 2);
            display.setColor(Pal::TrimDay); display.drawRFrame(dx[i], 75, dw[i], 28, 2);
        }
        const int iconX = dw[i] >= 50 ? dx[i] + 4 : dx[i] + (dw[i] - 16) / 2;
        drawIconBadge(tabIcons[i], iconX, 81, on);
        if (dw[i] >= 54) {
            display.setFont(u8g2_font_6x10_tf);
            display.setColor(on ? Pal::Fur : Pal::Ink);
            fitText(dx[i] + 22, 93, dw[i] - 25, tabNames[i]);
        }
        if (!on) {
            const bool badge = (i == 1 && hCount && hDone == hCount) || (i == 2 && tCount && tDone == tCount) || (i == 3 && !work.questClaimed && work.due() && work.done() == work.due());
            if (badge) { display.setColor(i == 3 ? Pal::Carrot : Pal::Leaf); display.drawDisc(dx[i] + dw[i] - 5, 80, 2); }
        }
    }
    display.setPen(Pal::Ink, Pal::Fur);
}

inline void menuTargetXY(Page page, unsigned idx, unsigned count, int& tx, int& ty) {
    tx = 4; ty = 20;
    if (page == Page::Root || page == Page::Care) {
        tx = 4 + int(idx % 2) * 77; ty = 21 + int(idx / 2) * 44;
    } else if (page == Page::Confirm) {
        tx = 4 + int(idx % 2) * 77; ty = 65;
    } else if (page == Page::Garden) {
        const int gxs[] = {4, 43, 82, 121};
        tx = gxs[idx < 4 ? idx : 0]; ty = 23;
    } else if (page == Page::Games) {
        tx = 10 + int(idx < 3 ? idx : 0) * 48; ty = 40;
    } else if (page == Page::Reminder) {
        tx = 4; ty = 39 + int(idx) * 23;
    } else if (page == Page::Habits || page == Page::Tasks) {
        unsigned first = windowStart(idx, count);
        tx = 3; ty = 20 + int(idx - first) * 22;
    } else if (page == Page::Haptics || page == Page::Sound || page == Page::RabbitGroup || page == Page::WorldGroup || page == Page::DeviceGroup || page == Page::Workshop || page == Page::LakeGroup) {
        tx = 4; ty = 20 + int(idx) * 22;
    } else {
        unsigned first = windowStart(idx, count);
        tx = 4; ty = 20 + int(idx - first) * 22;
    }
}

inline void drawNavigation(uint32_t now) {
    unsigned count = menuCount(nav.page); if (nav.index >= count) nav.index = 0;
    shownRevision = work.revision; shownPage = nav.page; shownIndex = nav.index;
    int targetX = 4, targetY = 20;
    menuTargetXY(nav.page, nav.index, count, targetX, targetY);
    menuAnim.tick(uint8_t(nav.page), nav.index, targetX, targetY, now);
    const int sx = menuAnim.slideX();

    display.setColor(Pal::SoftCard); display.drawBox(0, 0, 160, 17);
    display.setFont(u8g2_font_6x10_tf);
    display.setColor(Pal::Ink); display.drawStr(5 + sx / 2, 12, pageName(nav.page));
    char n[32]; snprintf(n, sizeof(n), "%u/%u", count ? unsigned(nav.index) + 1 : 0, count);
    display.setColor(Pal::Muted); rightText(155, 12, n);
    display.setColor(Pal::TrimDay); display.drawHLine(0, 17, 160);
    display.setPen(Pal::Ink, Pal::Fur);

    if (nav.page == Page::Root) {
        snprintf(n, sizeof(n), "%u/%u today", todayWorkDone(), todayWorkTotal());
        if (nav.index != 0) drawTileCard(4, 21, 75, 42, "today", n, 2, false, false);
        if (nav.index != 1) drawTileCard(81, 21, 75, 42, "buddy", activityName(life.activity()), 0, false, false);
        if (nav.index != 2) drawTileCard(4, 65, 75, 42, "explore", adventure.ready(utcNow()) ? "loot ready" : adventure.active() ? "away" : "world & pond", 5, false, false);
        if (nav.index != 3) drawTileCard(81, 65, 75, 42, "device", motionUiState() == MotionInputState::Ready ? "tilt ready" : "settings", 9, false, false);
        display.setColor(Pal::Ink); display.drawRBox(menuAnim.x(), menuAnim.y(), 75, 42, 2);
        if (nav.index == 0) drawTileCard(4, 21, 75, 42, "today", n, 2, true, false);
        else if (nav.index == 1) drawTileCard(81, 21, 75, 42, "buddy", activityName(life.activity()), 0, true, false);
        else if (nav.index == 2) drawTileCard(4, 65, 75, 42, "explore", adventure.ready(utcNow()) ? "loot ready" : adventure.active() ? "away" : "world & pond", 5, true, false);
        else drawTileCard(81, 65, 75, 42, "device", motionUiState() == MotionInputState::Ready ? "tilt ready" : "settings", 9, true, false);
    } else if (nav.page == Page::TodayGroup) {
        drawTodayOverview(now);
    } else if (nav.page == Page::Habits || nav.page == Page::Tasks) {
        drawChecklist(now, count);
    } else if (nav.page == Page::Garden) {
        drawGarden(now);
    } else if (nav.page == Page::Fishing || nav.page == Page::Aquarium) {
        drawLake(now, nav.page == Page::Aquarium);
    } else if (nav.page == Page::Games) {
        drawMemory(now);
    } else if (nav.page == Page::Reminder) {
        drawBurrowSparkle(9, 27);
        display.setFont(u8g2_font_6x10_tf);
        display.setColor(Pal::Ink); fitText(18, 31, 138, reminderText);
        const char* names[] = {"Open checklist", "Snooze 10 min", "Dismiss"};
        for (unsigned i = 0; i < 3; i++) if (nav.index != i) drawRetroCard(4, 39 + int(i) * 23, 152, 20, false);
        int py = menuAnim.y(); if (py < 39) py = 39; if (py > 85) py = 85;
        drawRetroCard(4, py, 152, 20, true, Pal::Carrot);
        for (unsigned i = 0; i < 3; i++) {
            int y = 39 + int(i) * 23; bool on = nav.index == i;
            display.setColor(on ? Pal::Fur : Pal::Ink);
            display.drawStr(12 + sx, y + 13, names[i]);
            if (on) { display.setColor(Pal::SunGold); rightText(149, y + 13, "2x"); }
        }
        display.setPen(Pal::Ink, Pal::Fur);
    } else if (nav.page == Page::Haptics) {
        for (unsigned i = 0; i < 4; i++) if (nav.index != i) drawRetroCard(4, 20 + int(i) * 22, 152, 20, false);
        int py = menuAnim.y(); if (py < 20) py = 20; if (py > 86) py = 86;
        drawRetroCard(4, py, 152, 20, true, Pal::Carrot);
        display.setFont(u8g2_font_6x10_tf);
        for (unsigned i = 0; i < 4; i++) {
            MenuCard c = card(nav.page, i); int y = 20 + int(i) * 22; bool on = nav.index == i;
            display.setColor(on ? Pal::Fur : Pal::Ink);
            fitText(11 + sx, y + 13, 70, c.title);
            if (i == 1) {
                const unsigned bars = hapticSettings.intensity / 25;
                for (unsigned b = 0; b < 4; b++) {
                    int bx = 92 + int(b) * 6;
                    if (b < bars) { display.setColor(on ? Pal::SunGold : Pal::Carrot); display.drawBox(bx, y + 6, 4, 8); }
                    else { display.setColor(on ? Pal::Muted : Pal::Line); display.drawHLine(bx, y + 13, 4); }
                }
            }
            char v[20];
            if (i == 0) snprintf(v, sizeof(v), "%s", hapticSettings.enabled ? "ON" : "OFF");
            else if (i == 1) snprintf(v, sizeof(v), "%u%%", unsigned(hapticSettings.intensity));
            else if (i == 2) snprintf(v, sizeof(v), "%s", hapticSettings.profile == 0 ? "soft" : hapticSettings.profile == 1 ? "bal" : "expr");
            else snprintf(v, sizeof(v), "2x knock");
            display.setColor(on ? Pal::Fur : Pal::Ink);
            if (!on && i == 0) display.setColor(hapticSettings.enabled ? Pal::LeafDark : Pal::Muted);
            rightText(150, y + 13, v);
        }
        display.setPen(Pal::Ink, Pal::Fur);
    } else if (nav.page == Page::Sound) {
        display.setColor(Pal::SoftCard); display.drawBox(92, 0, 66, 16);
        display.setFont(u8g2_font_6x10_tf);
        display.setColor(Pal::Berry); rightText(155, 12, "gpio 5");

        for (unsigned i = 0; i < 4; i++) if (nav.index != i) drawRetroCard(4, 20 + int(i) * 22, 102, 20, false);
        int py = menuAnim.y(); if (py < 20) py = 20; if (py > 86) py = 86;
        drawRetroCard(4, py, 102, 20, true, Pal::Berry);
        for (unsigned i = 0; i < 4; i++) {
            MenuCard c = card(nav.page, i); int y = 20 + int(i) * 22; bool on = nav.index == i;
            display.setColor(on ? Pal::Fur : Pal::Ink);
            fitText(10 + sx, y + 13, 46, c.title);
            if (i == 1) {
                const unsigned bars = soundSettings.volume / 25;
                static const uint8_t eqCols[4] = {Pal::Leaf, Pal::Leaf, Pal::SunGold, Pal::Carrot};
                for (unsigned b = 0; b < 4; b++) {
                    int bx = 54 + int(b) * 5, bh = 3 + int(b) * 2;
                    if (b < bars) { display.setColor(eqCols[b]); display.drawBox(bx, y + 14 - bh, 3, bh); }
                    else { display.setColor(on ? Pal::Muted : Pal::Line); display.drawPixel(bx + 1, y + 13); }
                }
            }
            char v[16];
            if (i == 0) snprintf(v, sizeof(v), "%s", soundSettings.enabled ? "ON" : "mute");
            else if (i == 1) snprintf(v, sizeof(v), "%u%%", unsigned(soundSettings.volume));
            else if (i == 2) snprintf(v, sizeof(v), "%s", soundVoiceName(soundSettings.voice));
            else snprintf(v, sizeof(v), "2x play");
            display.setColor(on ? Pal::Fur : Pal::Ink);
            if (!on && i == 0) display.setColor(soundSettings.enabled ? Pal::LeafDark : Pal::Muted);
            rightText(101, y + 13, v);
        }
        drawRetroCard(110, 20, 46, 86, false);
        thumbnail(soundSettings.enabled ? Clip::Dance : Clip::Sleep, now, 113, 42 + menuAnim.hopY());
        if (soundSettings.enabled) drawColorIcon(17, 127, 26 + int((now / 260) % 3));
        display.setPen(Pal::Ink, Pal::Fur);
    } else if (nav.page == Page::Motion) {
        const MotionInputState st = motionUiState();
        const MotionCore& mc = motion.state();
        const bool sensed = motion.available() && motionSettings.enabled && mc.baselineArmed();
        const bool rollHot = sensed && fabsf(mc.rollAngle()) >= mc.enterThreshold();
        const bool pitchHot = sensed && fabsf(mc.pitchAngle()) >= mc.enterThreshold();

        display.setColor(Pal::SoftCard); display.drawBox(76, 0, 82, 16);
        display.setFont(u8g2_font_6x10_tf);
        display.setColor(st == MotionInputState::Ready ? Pal::LeafDark : Pal::Carrot);
        rightText(155, 12, st == MotionInputState::Ready ? motionSensitivityName(motionSettings.sensitivity) : motionStateLabel(st));

        const int sxp = 4, sy = 22, sw = 64, sh = 64, cx = 36, cy = 54;
        drawRetroCard(sxp, sy, sw, sh, false);
        display.setColor(Pal::Muted);
        display.drawVLine(cx, sy + 2, 3); display.drawVLine(cx, sy + sh - 5, 3);
        display.drawHLine(sxp + 2, cy, 3); display.drawHLine(sxp + sw - 5, cy, 3);

        if (motion.available() && motionSettings.enabled) {
            const int enterR = motionRadiusPx(motionRig.enterDegVis(), 24, 28.0f);
            const int exitR = motionRadiusPx(motionRig.exitDegVis(), 24, 28.0f);
            display.setColor(Pal::Line); display.drawCircle(cx, cy, enterR);
            display.setColor(Pal::Muted);
            display.drawPixel(cx - exitR, cy - exitR); display.drawPixel(cx + exitR, cy - exitR);
            display.drawPixel(cx - exitR, cy + exitR); display.drawPixel(cx + exitR, cy + exitR);
            display.drawPixel(cx, cy);
        }
        if (st == MotionInputState::Absent || st == MotionInputState::Off) {
            display.setColor(Pal::Muted); display.drawCircle(cx, cy, 6);
            display.setColor(Pal::RedAlert); display.drawLine(cx - 7, cy - 7, cx + 7, cy + 7);
        } else if (st == MotionInputState::Arming) {
            const unsigned ap = mc.baselineNeed() ? motionHoldPercent(mc.baselineProgress(), mc.baselineNeed()) : 0u;
            const int calR = 4 + int((100u - ap) * 18u / 100u);
            display.setColor(Pal::Carrot); display.drawCircle(cx, cy, calR);
        } else {
            const MotionDominantDir dom = motionDominantDir(mc.rollAngle(), mc.pitchAngle(), mc.enterThreshold() * 0.65f);
            display.setColor(Pal::Carrot);
            if (dom == MotionDominantDir::Left) { display.drawLine(sxp + 3, cy, sxp + 7, cy - 3); display.drawLine(sxp + 3, cy, sxp + 7, cy + 3); }
            else if (dom == MotionDominantDir::Right) { display.drawLine(sxp + sw - 4, cy, sxp + sw - 8, cy - 3); display.drawLine(sxp + sw - 4, cy, sxp + sw - 8, cy + 3); }
            else if (dom == MotionDominantDir::Back) { display.drawLine(cx, sy + 3, cx - 3, sy + 7); display.drawLine(cx, sy + 3, cx + 3, sy + 7); }
            else if (dom == MotionDominantDir::Forward) { display.drawLine(cx, sy + sh - 4, cx - 3, sy + sh - 8); display.drawLine(cx, sy + sh - 4, cx + 3, sy + sh - 8); }

            if (motionRig.rippleActive(now, 460)) {
                display.setColor(Pal::SunGold);
                display.drawCircle(cx, cy, motionRig.rippleRadius(now, 25, 460));
            }
            display.setColor(Pal::Water);
            for (unsigned k = 3; k >= 1; --k) {
                int tx = cx, ty = cy;
                motionOrbXY(motionRig.trailRoll(k), motionRig.trailPitch(k), cx, cy, 22, 28.0f, tx, ty);
                display.drawDisc(tx, ty, 1);
            }
            int ox = cx, oy = cy;
            motionOrbXY(motionRig.roll(), motionRig.pitch(), cx, cy, 22, 28.0f, ox, oy);
            if (mc.navigationAxisLocked()) {
                display.setColor(Pal::Carrot);
                display.drawPixel((cx + ox) / 2, (cy + oy) / 2);
                display.drawFrame(ox - 4, oy - 4, 9, 9); display.drawDisc(ox, oy, 1);
            } else {
                display.setColor(rollHot || pitchHot ? Pal::Carrot : Pal::Leaf);
                display.drawDisc(ox, oy, 3);
                if (rollHot || pitchHot) display.drawCircle(ox, oy, 5);
            }
        }

        unsigned pct = 0;
        if (motionRig.rippleActive(now, 220)) pct = 100;
        else if (st == MotionInputState::Arming && mc.baselineNeed()) pct = motionHoldPercent(mc.baselineProgress(), mc.baselineNeed());
        else if (mc.navigationAxisLocked()) pct = motionHoldPercent(mc.neutralFor(now), mc.neutralRearmWindow());
        else if (rollHot || pitchHot) pct = motionHoldPercent(mc.stillFor(now), mc.settleWindow());
        display.setColor(Pal::SoftCard); display.drawRBox(71, 22, 5, 64, 1);
        display.setColor(Pal::TrimDay); display.drawRFrame(71, 22, 5, 64, 1);
        if (pct) { int fh = int(60u * pct / 100u); if (fh > 0) { display.setColor(mc.navigationAxisLocked() ? Pal::Carrot : Pal::Leaf); display.drawBox(72, 85 - fh, 3, fh); } }

        display.setFont(u8g2_font_6x10_tf);
        if (motionRig.bannerActive(now, 850)) {
            unsigned bw = uiEase(motionRig.bannerElapsed(now), 140, 76);
            display.setColor(Pal::Carrot); display.drawRBox(80, 22, bw < 20 ? 20 : bw, 15, 2);
            display.setColor(Pal::Fur); fitText(84, 33, 70, motionEventBanner(motionRig.lastEvent()));
        } else if (motionRig.autoLevelBannerActive(now, 750)) {
            unsigned bw = uiEase(motionRig.autoLevelElapsed(now), 140, 76);
            display.setColor(Pal::Leaf); display.drawRBox(80, 22, bw < 20 ? 20 : bw, 15, 2);
            display.setColor(Pal::Fur); fitText(84, 33, 70, "+ levelled");
        } else {
            char coach[24];
            if (st == MotionInputState::Absent) snprintf(coach, sizeof(coach), "No MPU6050");
            else if (st == MotionInputState::Off) snprintf(coach, sizeof(coach), "Input is off");
            else if (st == MotionInputState::Arming) motionProgressLabel(st, mc.baselineProgress(), mc.baselineNeed(), coach, sizeof(coach));
            else if (st == MotionInputState::Gated) snprintf(coach, sizeof(coach), "focus paused");
            else if (mc.isFlipped()) snprintf(coach, sizeof(coach), "face-down");
            else if (mc.navigationAxisLocked()) snprintf(coach, sizeof(coach), "centre pose");
            else if (rollHot || pitchHot) snprintf(coach, sizeof(coach), "hold steady");
            else snprintf(coach, sizeof(coach), "lean or tap");
            display.setColor(rollHot || pitchHot ? Pal::Carrot : Pal::Ink);
            fitText(80, 33, 76, coach);
        }

        display.setColor(Pal::Line); display.drawHLine(80, 39, 76);
        if (sensed) {
            int rDeg = int(mc.rollAngle()), pDeg = int(mc.pitchAngle());
            if (rDeg < -99) rDeg = -99; if (rDeg > 99) rDeg = 99;
            if (pDeg < -99) pDeg = -99; if (pDeg > 99) pDeg = 99;
            char ang[16]; snprintf(ang, sizeof(ang), "R%+d P%+d", rDeg, pDeg);
            display.setColor(Pal::Ink); display.drawStr(80, 52, ang);
            const char* poseTag = mc.isFlipped() ? "FLP" : mc.isLifted() ? "HND" : mc.navigationAxisLocked() ? "LCK" : "";
            if (poseTag[0]) { display.setColor(mc.isFlipped() ? Pal::Berry : Pal::Carrot); rightText(156, 52, poseTag); }
        } else if (st == MotionInputState::Arming) {
            display.setColor(Pal::Muted); fitText(80, 52, 76, "rest on desk");
        } else {
            display.setColor(Pal::Muted); fitText(80, 52, 76, st == MotionInputState::Absent ? "check wire" : "2x pwr");
        }

        const int cxs[] = {79, 105, 132}, cws[] = {24, 25, 25};
        const char* labels[] = {"PWR", "FEL", "ZRO"};
        for (unsigned i = 0; i < 3; i++) {
            const int bx = cxs[i], bw = cws[i]; const bool sel = nav.index == i;
            drawRetroCard(bx, 60, bw, 36, sel, Pal::Carrot);
            display.setColor(sel ? Pal::Fur : Pal::Ink);
            display.setFont(u8g2_font_5x7_tr);
            display.drawStr(bx + 4, 71, labels[i]);
            if (i == 0) {
                display.drawStr(bx + 4, 86, motionSettings.enabled ? "ON" : "OFF");
                if (motionSettings.enabled) { display.setColor(Pal::LeafLight); display.drawDisc(bx + bw - 5, 90, 2); }
            } else if (i == 1) {
                const unsigned lvl = motionSettings.sensitivity <= 2 ? motionSettings.sensitivity : 1;
                for (unsigned b = 0; b < 3; b++) {
                    int bh = 3 + int(b) * 2;
                    if (b <= lvl) { display.setColor(sel ? Pal::SunGold : Pal::Carrot); display.drawBox(bx + 4 + int(b) * 4, 89 - bh, 3, bh); }
                    else { display.setColor(sel ? Pal::Muted : Pal::Line); display.drawHLine(bx + 4 + int(b) * 4, 88, 3); }
                }
                display.setColor(sel ? Pal::Fur : Pal::Ink);
                display.drawStr(bx + 17, 89, lvl == 0 ? "G" : lvl == 2 ? "Q" : "B");
            } else {
                display.setColor(sel ? Pal::LeafLight : Pal::Water);
                display.drawCircle(bx + 7, 86, 3);
                display.drawVLine(bx + 7, 82, 9); display.drawHLine(bx + 3, 86, 9);
                display.setColor(sel ? Pal::Fur : Pal::Ink);
                display.drawStr(bx + 13, 89, "2x");
            }
        }
        display.setPen(Pal::Ink, Pal::Fur);
    } else if (nav.page == Page::Care) {
        const char* names[] = {"Feed", "Pet", "Play", "Rest"}; const char* subs[] = {"Yummy", "Cuddle", "Binky", "Nap"}; unsigned icons[] = {13, 0, 14, 15};
        for (unsigned i = 0; i < 4; i++) if (nav.index != i) drawTileCard(4 + (i % 2) * 77, 21 + (i / 2) * 44, 75, 42, names[i], subs[i], icons[i], false, false);
        display.setColor(Pal::Ink); display.drawRBox(menuAnim.x(), menuAnim.y(), 75, 42, 2);
        const unsigned si = nav.index < 4 ? nav.index : 0;
        drawTileCard(4 + (si % 2) * 77, 21 + (si / 2) * 44, 75, 42, names[si], subs[si], icons[si], true, false);
        drawBurrowHeart(77, 60 + menuAnim.hopY());
        display.setPen(Pal::Ink, Pal::Fur);
    } else if (nav.page == Page::RabbitGroup || nav.page == Page::WorldGroup || nav.page == Page::DeviceGroup || nav.page == Page::Workshop || nav.page == Page::LakeGroup) {
        for (unsigned i = 0; i < count; i++) if (nav.index != i) drawRetroCard(4, 20 + int(i) * 22, 102, 20, false);
        int py = menuAnim.y(); if (py < 20) py = 20; if (py > 86) py = 86;
        drawRetroCard(4, py, 102, 20, true, Pal::Carrot);
        display.setFont(u8g2_font_6x10_tf);
        for (unsigned i = 0; i < count; i++) {
            MenuCard c = card(nav.page, i); int y = 20 + int(i) * 22; bool on = i == nav.index;
            drawIconBadge(c.icon, 9 + sx, y + 2, on);
            display.setColor(on ? Pal::Fur : Pal::Ink);
            fitText(28 + sx, y + 13, 66, c.title);
            if (on) {
                unsigned d = uiEase(now - nav.changedAt, 140, 3);
                display.setColor(Pal::SunGold);
                display.drawLine(97 - d, y + 6, 101 - d, y + 10); display.drawLine(101 - d, y + 10, 97 - d, y + 14);
            }
        }
        drawRetroCard(110, 20, 46, 86, false);
        Clip subClip = Clip::Idle;
        if (nav.page == Page::RabbitGroup) subClip = nav.index == 0 ? Clip::Happy : (nav.index == 1 ? Clip::Idle : Clip::Dance);
        else if (nav.page == Page::WorldGroup || nav.page == Page::LakeGroup) subClip = nav.index == 1 ? Clip::Garden : Clip::Sniff;
        else if (nav.page == Page::Workshop) subClip = Clip::Curious;
        else subClip = Clip::Ear;
        thumbnail(subClip, now, 113, 34 + menuAnim.hopY());
        if (((now / 400) % 3) == 0) drawBurrowSparkle(148, 28);
        snprintf(n, sizeof(n), "0%u", unsigned(nav.index) + 1);
        display.setColor(Pal::Muted); display.drawStr(126, 95, n);
        display.setPen(Pal::Ink, Pal::Fur);
    } else if (nav.page == Page::Stats) {
        display.setColor(Pal::SoftCard); display.drawBox(66, 0, 92, 16);
        snprintf(n, sizeof(n), "%s * %luXP", growthStage(pet), (unsigned long)pet.xp);
        display.setFont(u8g2_font_6x10_tf);
        display.setColor(Pal::Carrot); rightText(155, 12, n);

        drawRetroCard(4, 22, 46, 82, false);
        Clip stClip = pet.happiness >= 75 ? Clip::Happy : (pet.energy <= 30 ? Clip::Drowse : Clip::Idle);
        thumbnail(stClip, now, 7, 28 + menuAnim.hopY());
        if (pet.bond >= 60) drawBurrowHeart(23, 78);
        else { display.setColor(Pal::Muted); fitText(8, 90, 38, moodName(pet.mood())); }

        const char* labels[] = {"HP", "EN", "FD", "BD"};
        const uint8_t barCols[] = {Pal::Rose, Pal::Water, Pal::Carrot, Pal::Leaf};
        unsigned v[] = {pet.happiness, pet.energy, pet.fullness, pet.bond};
        for (unsigned i = 0; i < 4; i++) {
            int y = 24 + int(i) * 21;
            display.setFont(u8g2_font_6x10_tf);
            display.setColor(Pal::Muted); display.drawStr(55, y + 11, labels[i]);
            unsigned animVal = uiEase(now - nav.changedAt, 280, v[i]);
            teMeterColor(73, y + 2, 60, 11, animVal, 100, v[i] <= 20 ? Pal::RedAlert : barCols[i]);
            snprintf(n, sizeof(n), "%u", v[i]);
            display.setColor(Pal::Ink); rightText(155, y + 11, n);
        }
        display.setPen(Pal::Ink, Pal::Fur);
    } else if (nav.page == Page::Focus && (work.focusDeadline || work.focusPaused)) {
        uint32_t u = utcNow(), r = work.focusPaused ? work.focusPaused : u && work.focusDeadline > u ? work.focusDeadline - u : 0;
        snprintf(n, sizeof(n), "%02lu:%02lu", (unsigned long)(r / 60), (unsigned long)(r % 60));
        display.setFont(u8g2_font_logisoso24_tn);
        display.setColor(Pal::Ink); display.drawStr(6, 50, u || work.focusPaused ? n : "--:--");
        display.setFont(u8g2_font_6x10_tf);
        display.setColor(Pal::Muted); display.drawStr(6, 68, work.focusPaused ? "taking a breather" : "reading together");
        uint32_t total = work.focusMinutes * 60;
        unsigned elapsed = (total > r) ? unsigned(total - r) : 0u;
        teMeterColor(6, 76, 94, 10, elapsed, total ? total : 1u, Pal::Carrot);
        drawRetroCard(108, 20, 48, 44, false);
        thumbnail(work.focusPaused ? Clip::Listen : Clip::Read, now, 112, 22);
        for (unsigned b = 0; b < 2; b++) {
            const int by = 68 + int(b) * 20;
            const bool sel = nav.index == b;
            drawRetroCard(104, by, 52, 17, sel, b == 1 ? Pal::RedAlert : Pal::Carrot);
            display.setColor(sel ? Pal::Fur : Pal::Ink);
            display.drawStr(111, by + 12, b == 0 ? (work.focusDeadline ? "pause" : "resume") : "cancel");
        }
        display.setPen(Pal::Ink, Pal::Fur);
    } else if (nav.page == Page::Focus && !work.focusDeadline && !work.focusPaused) {
        const unsigned idx = nav.index < FOCUS_PRESET_COUNT ? nav.index : FOCUS_DEFAULT_INDEX;
        const unsigned minutes = focusMinutesForIndex(idx);
        const uint32_t u = utcNow();

        display.setColor(Pal::SoftCard); display.drawBox(0, 0, 160, 17);
        display.setColor(Pal::TrimDay); display.drawHLine(0, 17, 160);
        display.setFont(u8g2_font_6x10_tf);
        display.setColor(Pal::Carrot); display.drawStr(5, 12, focusCozyLabel(idx));
        display.setColor(Pal::Muted);
        if (u && pet.zoneSet) {
            unsigned endMin = unsigned((int64_t(u) / 60 + pet.utcOffset + int64_t(minutes) + 1440) % 1440);
            snprintf(n, sizeof(n), "ends %02u:%02u", endMin / 60, endMin % 60);
            rightText(155, 12, n);
        } else {
            snprintf(n, sizeof(n), "%u/%u", idx + 1, unsigned(FOCUS_PRESET_COUNT));
            rightText(155, 12, n);
        }

        drawRetroCard(108, 22, 48, 82, false);
        const AnimClip& rc = clipData(Clip::Read);
        const MotionSample rs = sampleClip(Clip::Read, now % rc.total);
        drawSprite(rs.frame, 112, 42 + focusDialAnim.bunnyLiftPx(), false);
        if (minutes >= 25 && ((now / 420) % 3) != 0) drawBurrowHeart(114, 28);
        else if (((now / 420) % 3) == 0) drawBurrowSparkle(116, 30);

        char duration[12]; snprintf(duration, sizeof(duration), "%u", minutes);
        display.setFont(u8g2_font_logisoso24_tn);
        const int dw = display.getStrWidth(duration);
        display.setFont(u8g2_font_6x10_tf);
        const int mw = display.getStrWidth("min");
        const int blockW = dw + 4 + mw;
        int numX = 16 + (70 - blockW) / 2 + focusDialAnim.digitShiftX();
        if (numX < 16) numX = 16;

        if (idx > 0) {
            const bool leaningL = motionUiState() == MotionInputState::Ready && motion.state().rollAngle() <= -motion.state().enterThreshold() * 0.7f;
            if (leaningL) { display.setColor(Pal::Carrot); display.drawRBox(3, 44, 12, 18, 2); display.setColor(Pal::Fur); }
            else display.setColor(Pal::Muted);
            display.drawStr(6, 57, "<");
        }
        if (idx + 1 < FOCUS_PRESET_COUNT) {
            const bool leaningR = motionUiState() == MotionInputState::Ready && motion.state().rollAngle() >= motion.state().enterThreshold() * 0.7f;
            if (leaningR) { display.setColor(Pal::Carrot); display.drawRBox(90, 44, 12, 18, 2); display.setColor(Pal::Fur); }
            else display.setColor(Pal::Muted);
            display.drawStr(93, 57, ">");
        }

        display.setFont(u8g2_font_logisoso24_tn);
        display.setColor(Pal::Ink); display.drawStr(numX, 64, duration);
        display.setFont(u8g2_font_6x10_tf);
        display.setColor(Pal::Muted); display.drawStr(numX + dw + 4, 62, "min");

        for (unsigned i = 0; i < FOCUS_PRESET_COUNT; i++) {
            const int tsx = 11 + int(i) * 9;
            display.setColor(i <= idx ? Pal::Carrot : Pal::Line);
            if (i == 0 || i == 4 || i == 7 || i == 9) display.drawVLine(tsx, 85, 5);
            else display.drawDisc(tsx, 87, 1);
        }
        int knobX = 11 + int(focusDialAnim.slotPos() * 9.0f + 0.5f);
        if (knobX < 9) knobX = 9;
        if (knobX > 95) knobX = 95;
        display.setColor(Pal::Carrot); display.drawRBox(knobX - 4, 82, 9, 11, 2);
        display.setColor(Pal::Ink); display.drawRFrame(knobX - 4, 82, 9, 11, 2);
        display.setPen(Pal::Ink, Pal::Fur);
    } else if (nav.page == Page::Studio) {
        const Clip selClip = Clip(nav.index < uint8_t(Clip::Count) ? nav.index : 0);
        const AnimClip& ac = clipData(selClip);
        const MotionSample ms = sampleClip(selClip, now % ac.total);
        drawRetroCard(110, 22, 46, 82, false);
        drawSprite(ms.frame, 113, 40 + (ms.lift < 0 ? ms.lift / 2 : 0), false);

        unsigned first = windowStart(nav.index, count);
        display.setFont(u8g2_font_6x10_tf);
        for (unsigned i = first; i < count && i < first + 3; i++) {
            bool on = (i == nav.index);
            int y = 22 + int(i - first) * 22;
            drawRetroCard(4, y, 102, 20, on, Pal::Berry);
            display.setColor(on ? Pal::Fur : Pal::Ink);
            fitText(11 + sx, y + 13, 90, CLIP_NAMES[i]);
        }
        snprintf(n, sizeof(n), "%u.%us * 2x play", ac.total / 1000, (ac.total % 1000) / 100);
        display.setColor(Pal::Muted); fitText(5, 101, 100, n);
        display.setPen(Pal::Ink, Pal::Fur);
    } else if (nav.page == Page::Confirm) {
        drawRetroCard(4, 20, 44, 42, false);
        thumbnail(Clip::Curious, now, 6, 21 + menuAnim.hopY());
        MenuCard c = card(nav.page, nav.index);
        display.setFont(u8g2_font_6x10_tf);
        display.setColor(Pal::Ink); fitText(53, 36, 103, c.detail);
        display.setColor(Pal::Muted); fitText(53, 52, 103, motionUiState() == MotionInputState::Ready ? "tilt l/r | 2x" : "tap | 2x ok");
        if (nav.index != 0) drawTileCard(4, 65, 75, 40, "no", "go back", 0, false, false);
        if (nav.index != 1) drawTileCard(81, 65, 75, 40, "yes", "confirm", 2, false, false);
        display.setColor(nav.index == 1 ? Pal::LeafDark : Pal::Ink);
        display.drawRBox(menuAnim.x(), 65, 75, 40, 2);
        if (nav.index == 0) drawTileCard(4, 65, 75, 40, "no", "go back", 0, true, false);
        else drawTileCard(81, 65, 75, 40, "yes", "confirm", 2, true, false);
    } else {
        if ((nav.page == Page::Shop || nav.page == Page::Quests) && count) {
            display.setColor(Pal::SoftCard); display.drawBox(90, 0, 68, 16);
            drawCoinIcon(96, 4);
            snprintf(n, sizeof(n), "%lu", (unsigned long)pet.coins);
            display.setFont(u8g2_font_6x10_tf);
            display.setColor(Pal::Carrot); rightText(155, 12, n);
        }
        unsigned first = windowStart(nav.index, count); unsigned y = 20;
        const int cardW = count > 3 ? 149 : 152;
        for (unsigned i = first; i < count && i < first + 3; i++) {
            MenuCard c = card(nav.page, i); bool on = i == nav.index; unsigned height = on ? 36 : 22;
            drawRetroCard(4, y, cardW, height, on, iconAccentColor(c.icon));
            drawIconBadge(c.icon, 10 + sx, y + (on ? 10 : 3), on);
            display.setFont(u8g2_font_6x10_tf);
            display.setColor(on ? Pal::Fur : Pal::Ink);
            fitText(29 + sx, y + (on ? 15 : 14), cardW - 34, c.title);
            if (on) {
                display.setColor(Pal::Biscuit);
                fitText(29, y + 29, cardW - 34, c.detail);
            }
            y += height + 2;
        }
        if (count > 3) {
            display.setColor(Pal::Line);
            for (int py = 22; py <= 102; py += 4) display.drawPixel(156, py);
            int thumbY = 20 + int(74.0f * (menuAnim.slot() / float(count - 1)) + 0.5f);
            if (thumbY < 20) thumbY = 20;
            if (thumbY > 94) thumbY = 94;
            display.setColor(Pal::Carrot); display.drawRBox(155, thumbY, 3, 10, 1);
        }
        if (nav.page == Page::Bag && count == 0) { display.setColor(Pal::Muted); display.drawStr(6, 44, "no discoveries yet"); }
    }

    display.setColor(Pal::SoftCard); display.drawBox(0, 111, 160, 17);
    display.setFont(u8g2_font_6x10_tf);
    if (toastText[0] && now - toastAt < 1800) {
        const int stripY = 111 + toastRisePx(uint32_t(now - toastAt));
        display.setColor(Pal::Ink); display.drawBox(0, stripY, 160, 17);
        display.setColor(Pal::Fur); centerLine(stripY + 12, toastText);
    } else if (reminderId >= 0 && nav.page != Page::Reminder && !work.focusDeadline) {
        display.setColor(Pal::RoseSoft); display.drawBox(0, 111, 160, 17);
        display.setColor(Pal::TrimDay); display.drawHLine(0, 110, 160);
        display.setColor(Pal::RedAlert); centerLine(123, "Reminder waiting");
    } else {
        display.setColor(Pal::TrimDay); display.drawHLine(0, 110, 160);
        const MotionInputState mst = motionUiState();
        if (!count) {
            display.setColor(Pal::Muted); centerLine(123, "Hold Back");
        } else if (nav.page == Page::Focus && !work.focusDeadline && !work.focusPaused) {
            display.setColor(Pal::Ink); centerLine(123, motionDialHint(mst));
        } else if (nav.page == Page::Stats || nav.page == Page::Aquarium) {
            display.setColor(Pal::Muted); centerLine(123, mst == MotionInputState::Ready ? "Back: tilt / 2x" : "2x or hold: back");
        } else if (nav.page == Page::Motion) {
            display.setColor(Pal::Muted); centerLine(123, "Tilt test | 2x set");
        } else if (mst == MotionInputState::Ready && nav.page != Page::Confirm && nav.page != Page::Reminder) {
            const MotionCore& mc = motion.state();
            drawMotionLane(3, 113, 44, true, mc.rollAngle(), mc.enterThreshold(), mc.exitThreshold(), mc.navigationAxisLocked());
            display.setColor(Pal::Ink); display.drawStr(52, 123, "2x ok");
            display.setColor(Pal::Muted); rightText(155, 123, "hold back");
        } else {
            display.setColor(Pal::Carrot); display.drawStr(4, 123, mst == MotionInputState::Ready ? "Tilt" : "1 Next");
            display.setColor(Pal::Ink); display.drawStr(52, 123, "2x ok");
            display.setColor(Pal::Muted); rightText(155, 123, "hold back");
        }
    }
    if (button.pressing()) { unsigned w = unsigned(button.holdElapsed(now) * 160 / GestureInput::HoldTime); display.setColor(Pal::Carrot); display.drawBox(0, 109, w > 160 ? 160 : w, 2); }
    else if (button.waiting()) { display.setColor(Pal::Carrot); display.drawBox(2, 108, 3, 3); display.drawBox(7, 108, 3, 3); }
    else if (now - nav.changedAt < 160) { unsigned w = uiEase(now - nav.changedAt, 160, 44); display.setColor(Pal::Carrot); display.drawBox(0, 18, w, 2); }
    display.resetPen();
}
