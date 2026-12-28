#pragma once

#include "TempoMap.h"

#include <juce_core/juce_core.h>

namespace beatit
{

struct ReaperProjectOptions
{
    juce::String trackName;          ///< name of the audio track
    juce::String audioFileName;      ///< the song, relative to the project folder
    juce::String sourceType = "WAVE";///< REAPER source type of the audio file (see sourceTypeFor)
    double audioLength = 0.0;        ///< length of the song, seconds
    double audioPosition = 0.0;      ///< where the song starts on the timeline (the pre-count silence)
};

/** Writes a REAPER project (.RPP): one track with the song on it, and a tempo
    envelope with one point per beat, so every beat of the project's grid lands
    on the detected beat of the recording.

    Tempo points are placed at the exact beat times (seconds), with a square
    shape, so no rounding builds up. Time signatures follow the same layout as
    the MIDI export: lead-in beats before the first detected beat, and a pickup
    bar if the first downbeat is not at the start of a bar. The track's timebase
    is Time, so later tempo edits don't move or stretch the audio. */
class ReaperExporter
{
public:
    struct TempoPoint
    {
        double time = 0.0;           ///< seconds
        double bpm = 120.0;          ///< quarter notes per minute
        int numerator = 0;           ///< time signature starting here, 0 = none
        int denominator = 0;
    };

    /** The tempo envelope for a grid (pre-count already applied, if any). */
    static std::vector<TempoPoint> tempoPoints (const BeatGrid& grid);

    /** The REAPER source type for an audio file, from its extension. */
    static juce::String sourceTypeFor (const juce::File& audioFile);

    /** The complete .RPP text. */
    static juce::String buildProject (const BeatGrid& grid, const ReaperProjectOptions& options);

    /** Creates projectFolder (if needed), copies the song into it and writes
        projectFolder/<projectName>.RPP. The grid must already include the
        pre-count, if any; the song is then placed after the pre-count silence.
        Returns the project file in `written`. */
    static juce::Result exportProject (const BeatGrid& grid, const PreCount& preCount,
                                       const juce::File& audioFile, double audioLength,
                                       const juce::File& projectFolder, const juce::String& projectName,
                                       juce::File& written);
};

} // namespace beatit
