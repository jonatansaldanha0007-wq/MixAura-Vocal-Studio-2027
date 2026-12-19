#pragma once
#include <cmath>

namespace mixaura
{
/** Display-only silence gate for the IN / OUT meters.
    It only decides what the meter SHOWS; it never touches the audio buffer.
    Hysteresis: the meter wakes when the peak reaches openDb and goes back to rest
    after the peak stays under closeDb for holdFrames editor frames (~30 Hz). */
struct MeterGate
{
    float openDb  = -54.0f; // internal threshold to wake the meter (adjust here)
    float closeDb = -60.0f; // below this the meter is considered silent
    int holdFrames = 8;     // ~260 ms before resting, avoids flicker at the end of phrases

    bool open = false;
    int below = 0;

    /** Returns the level to display in dBFS, or -200 when the meter must stay still. */
    float process (float linearPeak) noexcept
    {
        const float db = (std::isfinite (linearPeak) && linearPeak > 1.0e-10f) ? 20.0f * std::log10 (linearPeak) : -200.0f;
        if (db >= openDb) { open = true; below = 0; }
        else if (open && db < closeDb) { if (++below >= holdFrames) { open = false; below = 0; } }
        else below = 0;
        return open ? db : -200.0f;
    }
    void reset() noexcept { open = false; below = 0; }
};
} // namespace mixaura
