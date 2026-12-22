#pragma once
#include <stdint.h>
#include "ChecklistUI.h"

// One motion vocabulary for the whole shell.
//
// teenage engineering's interfaces feel designed rather than assembled because
// every transition is one of two or three curves at one of three durations.
// This header exists so no draw site invents its own number again: settle,
// pop, check and anticipate are the only timings the device has.
namespace pocketpal {

// Durations in ms. Keep these few.
enum : uint32_t {
    kAnticipateMs = 90,   // crouch before a reaction (2-3 frames at 30 fps)
    kSettleMs     = 140,  // selection underline, small arrivals
    kToastMs      = 180,  // strip content reveal
    kCheckMs      = 220,  // check mark draw-on
    kProgressMs   = 320,  // meter fill, the slowest thing on screen
};

// Anticipation: a 1 px crouch for the first half of the window, then release.
// Physical objects load before they move; a sprite that pops without it reads as
// a texture swap instead of a body.
inline int anticipationPx(uint32_t ageMs) {
    if (ageMs >= kAnticipateMs) return 0;
    return ageMs < (kAnticipateMs / 2) ? 1 : 0;
}

// Toast strip: enters 2 px low and rises into place, ease-out only.
inline int toastRisePx(uint32_t ageMs) {
    if (ageMs >= kToastMs) return 0;
    return 2 - int(uiEase(ageMs, kToastMs, 2));
}

} // namespace pocketpal