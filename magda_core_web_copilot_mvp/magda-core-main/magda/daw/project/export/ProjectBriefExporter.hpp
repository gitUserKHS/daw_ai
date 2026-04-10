#pragma once

#include <juce_core/juce_core.h>

namespace magda {

enum class ExportScopeMode {
    EntireProject,
    CurrentSelection,
    SelectedTracks,
    SelectedClips,
    SelectedBars
};

struct ExportOptions {
    juce::String goalHint;
    bool selectionOnly = false;
    bool includeClipDetails = true;
    ExportScopeMode scopeMode = ExportScopeMode::EntireProject;
};

/**
 * @brief Converts current MAGDA project state into structured text for web LLM workflows.
 */
class ProjectBriefExporter {
  public:
    static juce::String exportMusicBrief(const ExportOptions& options = {});
    static juce::String exportAnalysisBrief(const ExportOptions& options = {});
    static juce::String exportSelectionBrief(const ExportOptions& options = {});
    static juce::String exportFullProjectJson();

  private:
    static juce::var buildMusicBriefVar(const ExportOptions& options, bool selectionOnly,
                                        const juce::String& formatName);
    static juce::var buildAnalysisBriefVar(const ExportOptions& options, bool selectionOnly,
                                           const juce::String& formatName);
};

}  // namespace magda
