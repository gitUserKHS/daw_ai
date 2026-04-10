#pragma once

#include <juce_core/juce_core.h>

#include <vector>

#include "../../core/ClipInfo.hpp"
#include "../../core/TrackInfo.hpp"
#include "../ProjectInfo.hpp"

namespace magda {

struct ClipSummary {
    juce::String name;
    juce::String kind;
    juce::String view;
    double startBar = 1.0;
    double lengthBars = 0.0;
    int noteCount = 0;
    int chordCount = 0;
    juce::String summary;
    juce::StringArray chords;
};

struct TrackSummary {
    juce::String name;
    juce::String role;
    juce::String type;
    bool selected = false;
    juce::String summary;
    int clipCount = 0;
    int midiClipCount = 0;
    int audioClipCount = 0;
    int noteCount = 0;
    juce::StringArray chords;
    std::vector<ClipSummary> clips;
};

/**
 * @brief Heuristic summariser for Web Copilot brief export.
 *
 * Converts raw track/clip data into compact, AI-friendly summaries.
 */
class ProjectSummaryAnalyzer {
  public:
    static juce::String inferTrackRole(const TrackInfo& track);

    static juce::StringArray collectChordNames(const std::vector<const ClipInfo*>& clips,
                                               int maxItems = 8);

    static juce::String describeMidiClip(const ClipInfo& clip, const ProjectInfo& project);
    static juce::String describeAudioClip(const ClipInfo& clip, const ProjectInfo& project);

    static TrackSummary summarizeTrack(const TrackInfo& track, const std::vector<ClipInfo>& clips,
                                       const ProjectInfo& project, bool includeClipDetails);

    static juce::String summarizeArrangement(const std::vector<TrackSummary>& tracks,
                                             double totalBars);

    static juce::StringArray suggestIssues(const std::vector<TrackSummary>& tracks,
                                           double totalBars);

  private:
    static juce::String densityLabelForClip(const ClipInfo& clip);
    static juce::String noteNameFromMidi(int midiNote);
    static juce::String clipDisplayName(const ClipInfo& clip);
    static juce::String clipViewName(const ClipInfo& clip);
    static double beatsPerBar(const ProjectInfo& project);
    static double toBarNumber(double beats, const ProjectInfo& project);
};

}  // namespace magda
