#include "ProjectSummaryAnalyzer.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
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

const TrackInfo* findTrackById(const std::vector<TrackInfo>& tracks, TrackId trackId) {
    for (const auto& track : tracks) {
        if (track.id == trackId)
            return &track;
    }
    return nullptr;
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

double ProjectSummaryAnalyzer::beatsPerBar(const ProjectInfo& project) {
    auto numerator = juce::jmax(1, project.timeSignatureNumerator);
    auto denominator = juce::jmax(1, project.timeSignatureDenominator);
    return static_cast<double>(numerator) * (4.0 / static_cast<double>(denominator));
}

double ProjectSummaryAnalyzer::toBarNumber(double beats, const ProjectInfo& project) {
    auto bpb = beatsPerBar(project);
    if (bpb <= 0.0)
        return 1.0;
    return (beats / bpb) + 1.0;
}

juce::String ProjectSummaryAnalyzer::densityLabelForClip(const ClipInfo& clip) {
    if (clip.type != ClipType::MIDI || clip.lengthBeats <= 0.0 || clip.midiNotes.empty())
        return {};

    auto density = static_cast<double>(clip.midiNotes.size()) / juce::jmax(1.0, clip.lengthBeats);
    if (density < 0.75)
        return "sparse";
    if (density < 2.0)
        return "medium density";
    if (density < 4.0)
        return "busy";
    return "very dense";
}

juce::String ProjectSummaryAnalyzer::midiNoteRangeSummary(const ClipInfo& clip) {
    if (clip.midiNotes.empty())
        return "";

    auto [minIt, maxIt] = std::minmax_element(
        clip.midiNotes.begin(), clip.midiNotes.end(), [](const auto& a, const auto& b) {
            return a.noteNumber < b.noteNumber;
        });

    return noteNameFromMidi(minIt->noteNumber) + "–" + noteNameFromMidi(maxIt->noteNumber);
}

juce::String ProjectSummaryAnalyzer::describeMidiClip(const ClipInfo& clip,
                                                      const ProjectInfo& project) {
    auto startBar = toBarNumber(clip.getStartBeats(project.tempo), project);
    auto endBar = toBarNumber(clip.getEndBeats(project.tempo), project);
    juce::StringArray parts;
    parts.add("bars " + juce::String(startBar, 1) + "–" + juce::String(endBar, 1));
    parts.add(juce::String(clip.midiNotes.size()) + " notes");

    auto density = densityLabelForClip(clip);
    if (density.isNotEmpty())
        parts.add(density);

    auto range = midiNoteRangeSummary(clip);
    if (range.isNotEmpty())
        parts.add("range " + range);

    auto chords = collectChordNames({&clip}, 4);
    if (!chords.isEmpty())
        parts.add("chords " + chords.joinIntoString(", "));

    return "MIDI " + parts.joinIntoString(", ");
}

juce::String ProjectSummaryAnalyzer::describeAudioClip(const ClipInfo& clip,
                                                       const ProjectInfo& project) {
    auto startBar = toBarNumber(clip.getStartBeats(project.tempo), project);
    auto endBar = toBarNumber(clip.getEndBeats(project.tempo), project);

    juce::StringArray parts;
    parts.add("bars " + juce::String(startBar, 1) + "–" + juce::String(endBar, 1));

    juce::File audioFile(clip.audioFilePath);
    if (audioFile.exists())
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
            auto folded = name.toLowerCase();
            if (seen.insert(folded).second)
                chords.add(name);
            if (chords.size() >= maxItems)
                return chords;
        }
    }

    return chords;
}

juce::String ProjectSummaryAnalyzer::summariseTrack(const TrackInfo& track,
                                                    const std::vector<const ClipInfo*>& clips,
                                                    const ProjectInfo& project) {
    if (clips.empty()) {
        return "No clips yet.";
    }

    int midiClipCount = 0;
    int audioClipCount = 0;
    int totalNotes = 0;
    double earliestBeat = std::numeric_limits<double>::max();
    double latestBeat = 0.0;
    juce::StringArray clipHighlights;

    for (auto* clip : clips) {
        if (clip == nullptr)
            continue;

        earliestBeat = std::min(earliestBeat, clip->getStartBeats(project.tempo));
        latestBeat = std::max(latestBeat, clip->getEndBeats(project.tempo));

        if (clip->type == ClipType::MIDI) {
            midiClipCount++;
            totalNotes += static_cast<int>(clip->midiNotes.size());
            if (clipHighlights.size() < 2)
                clipHighlights.add(describeMidiClip(*clip, project));
        } else {
            audioClipCount++;
            if (clipHighlights.size() < 2)
                clipHighlights.add(describeAudioClip(*clip, project));
        }
    }

    juce::StringArray parts;
    parts.add(juce::String(clips.size()) + " clip" + (clips.size() == 1 ? "" : "s"));
    if (midiClipCount > 0)
        parts.add(juce::String(midiClipCount) + " MIDI");
    if (audioClipCount > 0)
        parts.add(juce::String(audioClipCount) + " audio");
    if (totalNotes > 0)
        parts.add(juce::String(totalNotes) + " total notes");

    if (earliestBeat != std::numeric_limits<double>::max()) {
        auto startBar = toBarNumber(earliestBeat, project);
        auto endBar = toBarNumber(latestBeat, project);
        parts.add("active around bars " + juce::String(startBar, 1) + "–" +
                  juce::String(endBar, 1));
    }

    auto chords = collectChordNames(clips, 6);
    if (!chords.isEmpty())
        parts.add("chords " + chords.joinIntoString(", "));

    juce::String summary = parts.joinIntoString(", ");
    if (!clipHighlights.isEmpty())
        summary << ". Highlights: " << clipHighlights.joinIntoString(" | ");

    auto role = inferTrackRole(track);
    if (role.isNotEmpty() && role != "general")
        summary = "Role " + role + ". " + summary;

    return summary;
}

std::vector<ArrangementWindowSummary> ProjectSummaryAnalyzer::estimateArrangementWindows(
    const std::vector<TrackInfo>& tracks, const std::vector<ClipInfo>& clips, const ProjectInfo& project,
    int barsPerWindow) {
    std::vector<ArrangementWindowSummary> windows;
    if (clips.empty())
        return windows;

    double maxEndBeats = 0.0;
    for (const auto& clip : clips)
        maxEndBeats = std::max(maxEndBeats, clip.getEndBeats(project.tempo));

    auto totalBars = juce::jmax(1, static_cast<int>(std::ceil(toBarNumber(maxEndBeats, project) - 1.0)));
    auto trackCount = juce::jmax(1, static_cast<int>(tracks.size()));

    for (int startBar = 1; startBar <= totalBars; startBar += barsPerWindow) {
        ArrangementWindowSummary window;
        window.startBar = startBar;
        window.endBar = juce::jmin(totalBars, startBar + barsPerWindow - 1);

        std::set<juce::String> roleSet;
        for (const auto& clip : clips) {
            auto clipStartBar = toBarNumber(clip.getStartBeats(project.tempo), project);
            auto clipEndBar = toBarNumber(clip.getEndBeats(project.tempo), project);
            if (clipEndBar < static_cast<double>(window.startBar) ||
                clipStartBar > static_cast<double>(window.endBar))
                continue;

            if (const auto* track = findTrackById(tracks, clip.trackId)) {
                if (!window.activeTrackNames.contains(track->name))
                    window.activeTrackNames.add(track->name);
                auto role = inferTrackRole(*track);
                if (role.isNotEmpty())
                    roleSet.insert(role);
            }
        }

        for (const auto& role : roleSet)
            window.activeRoles.add(role);

        auto ratio = static_cast<double>(window.activeTrackNames.size()) /
                     static_cast<double>(trackCount);
        if (ratio < 0.2)
            window.density = "very sparse";
        else if (ratio < 0.45)
            window.density = "sparse";
        else if (ratio < 0.75)
            window.density = "medium";
        else
            window.density = "dense";

        windows.push_back(std::move(window));
    }

    return windows;
}

juce::StringArray ProjectSummaryAnalyzer::findPotentialGaps(
    const std::vector<ArrangementWindowSummary>& windows, int maxItems) {
    juce::StringArray issues;
    for (const auto& window : windows) {
        if (window.activeTrackNames.isEmpty()) {
            issues.add("Bars " + juce::String(window.startBar) + "–" + juce::String(window.endBar) +
                       ": no active clips detected.");
        } else if (window.activeTrackNames.size() == 1) {
            issues.add("Bars " + juce::String(window.startBar) + "–" + juce::String(window.endBar) +
                       ": only " + window.activeTrackNames[0] + " is active.");
        }

        if (issues.size() >= maxItems)
            break;
    }
    return issues;
}

juce::String ProjectSummaryAnalyzer::describeKey(const ProjectInfo& project) {
    if (project.keyRoot < 0 || project.keyRoot > 11)
        return "Unknown";

    static constexpr const char* pitchClasses[] = {"C",  "C#", "D",  "Eb", "E", "F",
                                                    "F#", "G",  "Ab", "A",  "Bb", "B"};

    juce::String result = pitchClasses[project.keyRoot];
    result << (project.keyQuality == 1 ? " minor" : " major");
    return result;
}

}  // namespace magda
