#pragma once

#include <juce_core/juce_core.h>

#include "../ProjectInfo.hpp"

namespace magda {

enum class ProjectBriefScopeMode {
    Auto,
    EntireProject,
    SelectedTrack,
    SelectedClip,
    TimeRange
};

struct ProjectBriefExportOptions {
    ProjectBriefScopeMode scopeMode = ProjectBriefScopeMode::Auto;
    juce::String goalHint;
    bool preferSelectionContext = true;
    int maxTracks = 24;
};

/**
 * @brief Builds AI-friendly structured text briefs from the current project.
 */
class ProjectBriefExporter {
  public:
    static juce::String exportMusicBrief(const ProjectBriefExportOptions& options = {});
    static juce::String exportAnalysisBrief(const ProjectBriefExportOptions& options = {});
    static juce::String exportSelectionBrief(const ProjectBriefExportOptions& options = {});
    static juce::String exportFullProjectJson();

  private:
    static juce::String exportBriefInternal(const juce::String& formatId,
                                            const ProjectBriefExportOptions& options,
                                            bool analysisMode);
};

}  // namespace magda
