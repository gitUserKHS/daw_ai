#include "ProjectSummaryAnalyzer.hpp"

#include <algorithm>
#include <set>

#include "../../core/TrackTypes.hpp"

namespace magda {
namespace {

juce::String lower(const juce::String& text) {
    return text.trim().toLowerCase();
}

bool containsAny(const juce::String& haystack, std::initializer_list<const char*> needles) {
    for (auto* needle : needles) {
        if (haystack.contains(needle))
            return true;
    }
    return false;
}

}  // namespace

juce::String ProjectSummaryAnalyzer::inferTrackRole(const TrackInfo& track) {
    auto name = lower(track.name);

    if (track.type == TrackType::Group)
        return "group";
    if (track.type == TrackType::Aux)
        return "aux";
    if (track.type == TrackType::MultiOut)
        return "multi-out";
    if (track.type == TrackType::Master)
        return "master";

    if (containsAny(name, {"drum", "kick", "snare", "hat", "perc", "tom", "clap"}))
        return "drums";
    if (containsAny(name, {"bass", "sub", "808"}))
        return "bass";
    if (containsAny(name, {"chord", "keys", "piano", "pad", "rhodes", "ep"}))
        return "harmonic";
    if (containsAny(name, {"lead", "melody", "hook", "arp"}))
        return "melody";
    if (containsAny(name, {"vocal", "vox", "voice", "sing"}))
        return "vocal";
    if (containsAny(name, {"fx", "riser", "impact", "sweep", "transition"}))
        return "effect";

    if (track.hasInstrument())
        return "instrument";

    return "general";
}

juce::String ProjectSummaryAnalyzer::noteNameFromMidi(int midiNote) {
    static constexpr const char* names[] = {"C",  "C#", "D",  "D#", "E", "F",
                                            "F#", "G",  "G#", "A",  "A#", "B"};
    auto pitchClass = ((midiNote % 12) + 12) % 12;
    auto octave = (midiNote / 12) - 1;
    return juce::String(names[pitchClass]) + juce::String(octave);
}

juce::String ProjectSummaryAnalyzer::clipDisplayName(const ClipInfo& clip) {
    return clip.name.isNotEmpty() ? clip.name : (juce::String(getClipTypeName(clip.type)) + " Clip");
}

juce::String ProjectSummaryAnalyzer::clipViewName(const ClipInfo& clip) {
    return clip.view == ClipView::Session ? "session" : "arrangement";
}

double ProjectSummaryAnalyzer::beatsPerBar(const ProjectInfo& project) {
    auto numerator = juce::jmax(1, project.timeSignatureNumerator);
    auto denominator = juce::jmax(1, project.timeSignatureDenominator);
    return static_cast<double>(numerator) * (4.0 / static_cast<double>(denominator));
}

double ProjectSummaryAnalyzer::toBarNumber(double beats, const ProjectInfo& project) {
    const auto bpb = beatsPerBar(project);
    if (bpb <= 0.0)
        return 1.0;
    return (beats / bpb) + 1.0;
}

juce::String ProjectSummaryAnalyzer::densityLabelForClip(const ClipInfo& clip) {
    if (clip.type != ClipType::MIDI || clip.lengthBeats <= 0.0 || clip.midiNotes.empty())
        return {};

    const auto density =
        static_cast<double>(clip.midiNotes.size()) / juce::jmax(1.0, clip.lengthBeats);
    if (density < 0.75)
        return "sparse";
    if (density < 2.0)
        return "medium density";
    if (density < 4.0)
        return "busy";
    return "very dense";
}

juce::StringArray ProjectSummaryAnalyzer::collectChordNames(const std::vector<const ClipInfo*>& clips,
                                                            int maxItems) {
    juce::StringArray chords;
    std::set<juce::String> seen;

    for (auto* clip : clips) {
        if (clip == nullptr)
            continue;
        for (const auto& chord : clip->chordAnnotations) {
            auto name = chord.chordName.trim();
            if (name.isEmpty())
                continue;
            if (seen.insert(name.toLowerCase()).second)
                chords.add(name);
            if (chords.size() >= maxItems)
                return chords;
        }
    }

    return chords;
}

juce::String ProjectSummaryAnalyzer::describeMidiClip(const ClipInfo& clip,
                                                      const ProjectInfo& project) {
    const auto startBar = toBarNumber(clip.getStartBeats(project.tempo), project);
    const auto endBar = toBarNumber(clip.getEndBeats(project.tempo), project);

    juce::StringArray parts;
    parts.add("bars " + juce::String(startBar, 1) + "-" + juce::String(endBar, 1));
    parts.add(juce::String(clip.midiNotes.size()) + " notes");

    const auto density = densityLabelForClip(clip);
    if (density.isNotEmpty())
        parts.add(density);

    if (!clip.midiNotes.empty()) {
        const auto [minIt, maxIt] = std::minmax_element(
            clip.midiNotes.begin(), clip.midiNotes.end(), [](const auto& a, const auto& b) {
                return a.noteNumber < b.noteNumber;
            });
        parts.add("range " + noteNameFromMidi(minIt->noteNumber) + "-" +
                  noteNameFromMidi(maxIt->noteNumber));
    }

    const auto chords = collectChordNames({&clip}, 4);
    if (!chords.isEmpty())
        parts.add("chords " + chords.joinIntoString(", "));

    return "MIDI " + parts.joinIntoString(", ");
}

juce::String ProjectSummaryAnalyzer::describeAudioClip(const ClipInfo& clip,
                                                       const ProjectInfo& project) {
    const auto startBar = toBarNumber(clip.getStartBeats(project.tempo), project);
    const auto endBar = toBarNumber(clip.getEndBeats(project.tempo), project);

    juce::StringArray parts;
    parts.add("bars " + juce::String(startBar, 1) + "-" + juce::String(endBar, 1));

    juce::File audioFile(clip.audioFilePath);
    if (audioFile.existsAsFile())
        parts.add("source " + audioFile.getFileName());
    else if (clip.audioFilePath.isNotEmpty())
        parts.add("source " + juce::File(clip.audioFilePath).getFileName());

    if (clip.loopEnabled)
        parts.add("looped");
    if (clip.warpEnabled)
        parts.add("warped");
    if (clip.autoTempo)
        parts.add("tempo-locked");
    if (clip.isReversed)
        parts.add("reversed");

    return "Audio " + parts.joinIntoString(", ");
}

TrackSummary ProjectSummaryAnalyzer::summarizeTrack(const TrackInfo& track,
                                                    const std::vector<ClipInfo>& clips,
                                                    const ProjectInfo& project,
                                                    bool includeClipDetails) {
    TrackSummary summary;
    summary.name = track.name;
    summary.role = inferTrackRole(track);
    summary.type = juce::String(getTrackTypeName(track.type)).toLowerCase();
    summary.clipCount = static_cast<int>(clips.size());

    std::vector<const ClipInfo*> clipPtrs;
    clipPtrs.reserve(clips.size());
    juce::StringArray clipHighlights;

    for (const auto& clip : clips) {
        clipPtrs.push_back(&clip);

        if (clip.type == ClipType::MIDI) {
            summary.midiClipCount++;
            summary.noteCount += static_cast<int>(clip.midiNotes.size());
            if (clipHighlights.size() < 2)
                clipHighlights.add(describeMidiClip(clip, project));
        } else {
            summary.audioClipCount++;
            if (clipHighlights.size() < 2)
                clipHighlights.add(describeAudioClip(clip, project));
        }

        if (includeClipDetails) {
            ClipSummary clipSummary;
            clipSummary.name = clipDisplayName(clip);
            clipSummary.kind = clip.type == ClipType::MIDI ? "midi" : "audio";
            clipSummary.view = clipViewName(clip);
            clipSummary.startBar = toBarNumber(clip.getStartBeats(project.tempo), project);
            const auto clipBeats = juce::jmax(0.0, clip.getEndBeats(project.tempo) -
                                                       clip.getStartBeats(project.tempo));
            clipSummary.lengthBars = clipBeats / juce::jmax(1.0, beatsPerBar(project));
            clipSummary.noteCount = static_cast<int>(clip.midiNotes.size());
            clipSummary.chordCount = static_cast<int>(clip.chordAnnotations.size());
            clipSummary.chords = collectChordNames({&clip}, 8);
            clipSummary.summary = clip.type == ClipType::MIDI ? describeMidiClip(clip, project)
                                                              : describeAudioClip(clip, project);
            summary.clips.push_back(std::move(clipSummary));
        }
    }

    summary.chords = collectChordNames(clipPtrs, 8);

    if (clips.empty()) {
        summary.summary = "No clips yet.";
        return summary;
    }

    juce::StringArray parts;
    parts.add(juce::String(summary.clipCount) + " clip" + (summary.clipCount == 1 ? "" : "s"));
    if (summary.midiClipCount > 0)
        parts.add(juce::String(summary.midiClipCount) + " MIDI");
    if (summary.audioClipCount > 0)
        parts.add(juce::String(summary.audioClipCount) + " audio");
    if (summary.noteCount > 0)
        parts.add(juce::String(summary.noteCount) + " notes");
    if (!summary.chords.isEmpty())
        parts.add("chords " + summary.chords.joinIntoString(", "));

    summary.summary = parts.joinIntoString(", ");
    if (!clipHighlights.isEmpty())
        summary.summary << ". Highlights: " << clipHighlights.joinIntoString(" | ");

    if (summary.role.isNotEmpty() && summary.role != "general")
        summary.summary = "Role " + summary.role + ". " + summary.summary;

    return summary;
}

juce::String ProjectSummaryAnalyzer::summarizeArrangement(const std::vector<TrackSummary>& tracks,
                                                          double totalBars) {
    if (tracks.empty())
        return "No tracks available.";

    int totalClips = 0;
    int activeTracks = 0;
    int totalNotes = 0;
    std::set<juce::String> roles;

    for (const auto& track : tracks) {
        totalClips += track.clipCount;
        totalNotes += track.noteCount;
        if (track.clipCount > 0)
            activeTracks++;
        if (track.role.isNotEmpty() && track.role != "general")
            roles.insert(track.role);
    }

    juce::StringArray parts;
    if (totalBars > 0.0)
        parts.add("about " + juce::String(totalBars, 1) + " bars");
    parts.add(juce::String(activeTracks) + " active tracks");
    parts.add(juce::String(totalClips) + " clips");
    if (totalNotes > 0)
        parts.add(juce::String(totalNotes) + " notes");
    if (!roles.empty()) {
        juce::StringArray roleNames;
        for (const auto& role : roles)
            roleNames.add(role);
        parts.add("roles " + roleNames.joinIntoString(", "));
    }

    return parts.joinIntoString(", ");
}

juce::StringArray ProjectSummaryAnalyzer::suggestIssues(const std::vector<TrackSummary>& tracks,
                                                        double totalBars) {
    juce::StringArray issues;

    if (tracks.empty()) {
        issues.add("No tracks were available for export.");
        return issues;
    }

    if (totalBars <= 0.0)
        issues.add("No arrangement clips were detected; the project may be empty or session-only.");

    bool hasDrums = false;
    bool hasBass = false;
    bool hasHarmony = false;
    bool hasMelody = false;
    bool hasMaterial = false;

    for (const auto& track : tracks) {
        hasMaterial = hasMaterial || track.clipCount > 0;
        hasDrums = hasDrums || track.role == "drums";
        hasBass = hasBass || track.role == "bass";
        hasHarmony = hasHarmony || track.role == "harmonic";
        hasMelody = hasMelody || track.role == "melody" || track.role == "vocal";

        if (track.selected && track.clipCount == 0)
            issues.add("Selected track '" + track.name + "' has no clips.");
    }

    if (!hasMaterial)
        issues.add("Tracks exist but no clips were found in the selected scope.");
    if (!hasDrums)
        issues.add("No drum-oriented track was detected.");
    if (!hasBass)
        issues.add("No bass-oriented track was detected.");
    if (!hasHarmony)
        issues.add("No harmonic track was detected.");
    if (!hasMelody)
        issues.add("No clear lead or vocal track was detected.");

    return issues;
}

}  // namespace magda
