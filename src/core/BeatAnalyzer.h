#pragma once

#include "TempoMap.h"

#include <juce_audio_basics/juce_audio_basics.h>
#include <functional>
#include <optional>

namespace beatit
{

/** Offline wrapper around BTrack (https://github.com/adamstark/BTrack).

    BTrack is a causal (real-time) tracker, so it needs a few seconds to lock on
    at the start of a song. Because we have the whole file we run it twice:
    forwards over the onset function and backwards over the time-reversed onset
    function, then stitch the backward result (good at the start) onto the
    forward result (good everywhere after warm-up) at a point where both agree.
*/
class BeatAnalyzer
{
public:
    /** Progress callback: receives 0..1, return false to cancel. */
    using ProgressFn = std::function<bool (float)>;

    static constexpr double analysisRate = 44100.0;   // BTrack's internal constants assume 44.1 kHz
    static constexpr int    trackerHop   = 512;
    static constexpr int    trackerFrame = 1024;
    static constexpr int    snapHop      = 128;
    static constexpr int    snapFrame    = 1024;

    static std::optional<AnalysisResult> analyze (const juce::AudioBuffer<float>& audio,
                                                  double sampleRate,
                                                  ProgressFn progress = {});

    /** Combines the forward and backward tracker passes (see BeatAnalyzer.cpp). */
    static std::vector<double> mergePasses (const std::vector<double>& forward,
                                            const std::vector<double>& backward,
                                            const AnalysisResult& analysis);

    /** Keeps the tempo steady through passages with too little onset
        evidence to track (breaks, sparse quiet sections, held chords).

        In such a passage the tracker freewheels and often drifts, so the
        bars around it no longer line up: it fits one beat too few or too many
        between the strong beats on either side. A run of weak beats between
        two strong beats is re-spaced evenly when the tempo before and after
        it agree and a whole number of beats at that tempo fills the run,
        while the tracker's own count does not. Snapping to transients later
        pulls the new beats onto any soft onsets inside the passage. */
    static std::vector<double> bridgeWeakSections (const std::vector<double>& beats, const AnalysisResult& analysis);

    static constexpr double strongFraction     = 1.0;   ///< strong beat (anchor): onset >= this * median beat onset
    static constexpr double anchorWindow       = 0.06;  ///< onset search window around a tracker beat (s)
    static constexpr int    maxBridgeBeats     = 32;    ///< longest weak run that is re-spaced
    static constexpr int    contextIntervals   = 8;     ///< strong-beat intervals measured on each side
    static constexpr double contextSeconds     = 15.0;  ///< ...within this distance of the run
    static constexpr double maxContextMismatch = 0.04;  ///< tempo before vs after (log ratio, ~4 %)
    static constexpr double maxBridgeError     = 0.03;  ///< re-spaced tempo vs context (log ratio, ~3 %)

    /** Mono mixdown resampled to 44.1 kHz (libsamplerate). */
    static std::vector<double> prepareMono (const juce::AudioBuffer<float>& audio, double sampleRate);
};

} // namespace beatit
