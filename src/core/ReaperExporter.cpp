#include "ReaperExporter.h"


namespace beatit
{

namespace
{
    /** REAPER quotes strings with ", or with ' or ` when the text contains a ". */
    juce::String quoted (const juce::String& s)
    {
        if (! s.containsChar ('"'))  return "\"" + s + "\"";
        if (! s.containsChar ('\'')) return "'" + s + "'";
        if (! s.containsChar ('`'))  return "`" + s + "`";
        return "\"" + s.replaceCharacter ('"', '\'') + "\"";
    }

    juce::String guid()
    {
        return "{" + juce::Uuid().toDashedString().toUpperCase() + "}";
    }

    juce::String num (double v, int decimals = 12)  { return juce::String (v, decimals); }

    /** REAPER packs a time signature as numerator + denominator * 65536. */
    int packTimeSignature (int numerator, int denominator) { return numerator + denominator * 65536; }
}

//==============================================================================
std::vector<ReaperExporter::TempoPoint> ReaperExporter::tempoPoints (const BeatGrid& grid)
{
    std::vector<TempoPoint> points;
    if (grid.isEmpty())
        return points;

    const auto layout = grid.computeLayout();
    const auto times = grid.fullBeatTimes (layout);
    const int den = juce::jlimit (1, 64, grid.denominator);
    const int bpb = std::max (1, grid.beatsPerBar);
    const double quartersPerBeat = 4.0 / den;

    points.reserve (times.size());
    for (size_t i = 0; i + 1 < times.size(); ++i)
    {
        TempoPoint p;
        p.time = times[i];
        // REAPER's tempo range is 1..960 BPM (quarter notes)
        p.bpm = juce::jlimit (1.0, 960.0, 60.0 * quartersPerBeat / std::max (1.0e-6, times[i + 1] - times[i]));

        if (i == 0)
        {
            p.numerator = layout.pickupBeats > 0 ? layout.pickupBeats : bpb;
            p.denominator = den;
        }
        else if (layout.pickupBeats > 0 && i == (size_t) layout.pickupBeats)
        {
            p.numerator = bpb;
            p.denominator = den;
        }

        points.push_back (p);
    }

    return points;
}

juce::String ReaperExporter::sourceTypeFor (const juce::File& f)
{
    const auto ext = f.getFileExtension().toLowerCase();
    if (ext == ".mp3")                    return "MP3";
    if (ext == ".flac")                   return "FLAC";
    if (ext == ".ogg")                    return "VORBIS";
    if (ext == ".opus")                   return "OPUS";
    if (ext == ".aif" || ext == ".aiff")  return "AIFF";
    if (ext == ".wav" || ext == ".wave" || ext == ".w64" || ext == ".bwf") return "WAVE";
    return "VIDEO";   // m4a, mp4, ...: REAPER decodes them through its video/media decoder
}

juce::String ReaperExporter::buildProject (const BeatGrid& grid, const ReaperProjectOptions& o)
{
    const auto points = tempoPoints (grid);
    const double firstBpm = points.empty() ? 120.0 : points.front().bpm;
    const int firstNum = points.empty() ? std::max (1, grid.beatsPerBar) : points.front().numerator;
    const int firstDen = points.empty() ? std::max (1, grid.denominator) : points.front().denominator;

    juce::String r;
    r.preallocateBytes (64 * (points.size() + 64));
    auto line = [&r] (int indent, const juce::String& text) { r << juce::String::repeatedString ("  ", indent) << text << "\n"; };

    line (0, "<REAPER_PROJECT 0.1 \"7.0/macOS-arm64\" " + juce::String (juce::Time::currentTimeMillis() / 1000) + " 0");
    line (1, "RIPPLE 0 0");
    line (1, "TIMELOCKMODE 1");
    line (1, "TEMPOENVLOCKMODE 1");
    line (1, "ITEMMIX 1");
    line (1, "TEMPO " + num (firstBpm, 10) + " " + juce::String (firstNum) + " " + juce::String (firstDen) + " 0");
    line (1, "PLAYRATE 1 0 0.25 4");
    line (1, "MASTER_NCH 2 2");
    line (1, "MASTER_VOLUME 1 0 -1 -1 1");

    // ---- tempo map: one square point per beat
    line (1, "<TEMPOENVEX");
    line (2, "EGUID " + guid());
    line (2, "ACT 0 -1");
    line (2, "VIS 1 0 1");
    line (2, "LANEHEIGHT 0 0");
    line (2, "ARM 0");
    line (2, "DEFSHAPE 1 -1 -1");
    for (const auto& p : points)
    {
        juce::String pt = "PT " + num (p.time) + " " + num (p.bpm, 10) + " 1";
        if (p.numerator > 0)
            pt << " " << packTimeSignature (p.numerator, p.denominator) << " 0 1";
        line (2, pt);
    }
    line (1, ">");

    // ---- the song, on a track with Time timebase
    const auto trackGuid = guid();
    line (1, "<TRACK " + trackGuid);
    line (2, "NAME " + quoted (o.trackName));
    line (2, "BEAT 0");
    line (2, "VOLPAN 1 0 -1 -1 1");
    line (2, "MUTESOLO 0 0 0");
    line (2, "NCHAN 2");
    line (2, "TRACKID " + trackGuid);
    line (2, "MAINSEND 1 0");
    line (2, "<ITEM");
    line (3, "POSITION " + num (o.audioPosition));
    line (3, "SNAPOFFS 0");
    line (3, "LENGTH " + num (o.audioLength));
    line (3, "LOOP 0");
    line (3, "ALLTAKES 0");
    line (3, "FADEIN 1 0 0 1 0 0 0");
    line (3, "FADEOUT 1 0 0 1 0 0 0");
    line (3, "MUTE 0 0");
    line (3, "BEAT 0");
    line (3, "SEL 0");
    line (3, "IGUID " + guid());
    line (3, "IID 1");
    line (3, "NAME " + quoted (o.audioFileName));
    line (3, "VOLPAN 1 0 1 -1");
    line (3, "SOFFS 0");
    line (3, "PLAYRATE 1 1 0 -1 0 0.0025");
    line (3, "CHANMODE 0");
    line (3, "GUID " + guid());
    line (3, "<SOURCE " + o.sourceType);
    line (4, "FILE " + quoted (o.audioFileName) + (o.sourceType == "MP3" ? " 1" : ""));
    line (3, ">");
    line (2, ">");
    line (1, ">");
    line (0, ">");
    return r;
}

juce::Result ReaperExporter::exportProject (const BeatGrid& grid, const PreCount& preCount,
                                            const juce::File& audioFile, double audioLength,
                                            const juce::File& folder, const juce::String& projectName,
                                            juce::File& written)
{
    if (grid.isEmpty())
        return juce::Result::fail ("There are no beats to export. Analyze the song first.");
    if (! audioFile.existsAsFile())
        return juce::Result::fail ("The song's audio file is no longer at " + audioFile.getFullPathName());

    if (! folder.isDirectory())
        if (const auto r = folder.createDirectory(); r.failed())
            return juce::Result::fail ("Could not create the folder " + folder.getFullPathName() + ": " + r.getErrorMessage());

    // copy the song next to the project (unless it is already there)
    const auto audioCopy = folder.getChildFile (audioFile.getFileName());
    if (audioCopy != audioFile)
    {
        juce::TemporaryFile temp (audioCopy);
        if (! audioFile.copyFileTo (temp.getFile()) || ! temp.overwriteTargetFileWithTemporary())
            return juce::Result::fail ("Could not copy " + audioFile.getFileName() + " to " + folder.getFullPathName());
    }

    ReaperProjectOptions o;
    o.trackName = audioFile.getFileNameWithoutExtension();
    o.audioFileName = audioCopy.getFileName();
    o.sourceType = sourceTypeFor (audioCopy);
    o.audioLength = audioLength;
    o.audioPosition = preCount.isActive() ? preCount.silenceSeconds() : 0.0;

    written = folder.getChildFile (juce::File::createLegalFileName (projectName) + ".RPP");
    if (! written.replaceWithText (buildProject (grid, o), false, false, "\n"))
        return juce::Result::fail ("Could not write " + written.getFullPathName());

    return juce::Result::ok();
}

} // namespace beatit
