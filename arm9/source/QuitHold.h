#ifndef GIMLIDS_QUIT_HOLD_H
#define GIMLIDS_QUIT_HOLD_H

class QuitHold {
public:
    // The existing VBlank handler extends the display period to about 50 Hz.
    // Count 101 full intervals after the first held sample to reach two seconds.
    static constexpr unsigned HoldIntervals = 101;

    bool Sample(bool held)
    {
        if (!held) samples = 0;
        else if (samples <= HoldIntervals) return ++samples == HoldIntervals + 1;
        return false;
    }

private:
    unsigned samples = 0;
};

#endif
