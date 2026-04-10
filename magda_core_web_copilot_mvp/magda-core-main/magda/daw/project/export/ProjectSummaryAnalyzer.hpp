#pragma once

#include <juce_core/juce_core.h>

#include <vector>

#include "../../core/ClipInfo.hpp"
#include "../../core/TrackInfo.hpp"
#include "../ProjectInfo.hpp"

namespace magda {

struct ArrangementWindowSummary {
    int startBar = 1;
    int endBar = 8;
    juce::String density;
    juce::StringArray activeTrackNames;
    juce::StringArray activeRoles;
};

/**
 * @brief Heuristic summariser for Web Copilot brief export.
 *
 * Converts raw track/clip data into compact, AI-friendly summaries.
 */
class ProjectSummaryAnalyzer {
  public:
    static juce::String inferTrackRole(const TrackInfo& track);

    static juce::String summariseTrack(const TrackInfo& track,
                                       const std::vector<const ClipInfo*>& clips,
                                       const ProjectInfo& project);

    static juce::StringArray collectChordNames(const std::vector<const ClipInfo*>& clips,
                                               int maxItems = 8);

    static juce::String describeMidiClip(const ClipInfo& clip, const ProjectInfo& project);
    static juce::String describeAudioClip(const ClipInfo& clip, const ProjectInfo& project);

    static std::vector<ArrangementWindowSummary> estimateArrangementWindows(
        const std::vector<TrackInfo>& tracks, const std::vector<ClipInfo>& clips,
        const ProjectInfo& project, int barsPerWindow = 8);

    static juce::StringArray findPotentialGaps(const std::vector<ArrangementWindowSummary>& windows,
                                               int maxItems = 6);

    static juce::String describeKey(const ProjectInfo& project);

    static juce::String midiNoteRangeSummary(const ClipInfo& clip);

    static double beatsPerBar(const ProjectInfo& project);
    static double toBarNumber(double beats, const ProjectInfo& project);

  private:
    static juce::String densityLabelForClip(const ClipInfo& clip);
    static juce::String noteNameFromMidi(int midiNote);
};

}  // namespace magda
