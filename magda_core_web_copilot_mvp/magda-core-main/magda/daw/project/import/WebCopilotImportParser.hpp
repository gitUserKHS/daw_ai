#pragma once

#include <juce_core/juce_core.h>

#include <vector>

#include "../../../agents/compact_parser.hpp"

namespace magda {

enum class WebCopilotInputFormat { Unknown, CompactV1, JsonV1, DslV1 };

struct ImportPreview {
    WebCopilotInputFormat format = WebCopilotInputFormat::Unknown;
    juce::String formatName;
    juce::String normalizedText;
    std::vector<Instruction> compactInstructions;
    juce::StringArray actions;
    juce::StringArray warnings;
    juce::StringArray targetTracks;
    int trackCreates = 0;
    int clipCreates = 0;
    int fxAdds = 0;
    int noteAdds = 0;
    int chordAdds = 0;
    int arpAdds = 0;
    bool destructive = false;
    bool valid = false;
    juce::String error;
};

struct WebCopilotApplyOptions {
    bool overwriteExistingClips = false;
};

class WebCopilotImportParser {
  public:
    ImportPreview parse(const juce::String& input) const;
    bool apply(const ImportPreview& preview, juce::String& outResults,
               const WebCopilotApplyOptions& options = {}) const;

    static juce::String normalizeInput(const juce::String& input);
    static juce::String detectFormatName(const juce::String& input);
};

}  // namespace magda
