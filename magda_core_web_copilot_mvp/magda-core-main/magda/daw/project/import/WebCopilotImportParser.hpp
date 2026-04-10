#pragma once

#include <juce_core/juce_core.h>

#include <vector>

#include "../../../agents/compact_parser.hpp"

namespace magda {
namespace dsl {
class Interpreter;
}

enum class WebCopilotFormat {
    Unknown,
    MagdaCompactV1,
    MagdaImportJsonV1,
    MagdaDslV1,
    LegacyCompact
};

struct ImportPreview {
    bool valid = false;
    bool destructive = false;
    WebCopilotFormat format = WebCopilotFormat::Unknown;
    juce::String detectedFormatName;
    juce::String error;
    juce::String warning;
    juce::StringArray summaryLines;
    std::vector<Instruction> instructions;
    juce::String rawDsl;
    int trackCreates = 0;
    int clipCreates = 0;
    int noteAdds = 0;
    int chordAdds = 0;
    int fxAdds = 0;
};

/**
 * @brief Parser and validator for manual ChatGPT-web import workflows.
 */
class WebCopilotImportParser {
  public:
    ImportPreview parse(const juce::String& rawText) const;

    static juce::String formatName(WebCopilotFormat format);

  private:
    static juce::String stripCodeFence(const juce::String& rawText);
    static std::vector<juce::String> tokenizePreservingQuotes(const juce::String& line);
    static juce::String trimQuotes(const juce::String& value);
    static bool isNumeric(const juce::String& value);
    static TrackRef parseTrackRefToken(const juce::String& token);

    ImportPreview parseCompactV1(const juce::String& text) const;
    ImportPreview parseImportJsonV1(const juce::String& text) const;
    ImportPreview parseDslV1(const juce::String& text) const;
    ImportPreview parseLegacyCompact(const juce::String& text) const;

    static void addPreviewLine(ImportPreview& preview, const juce::String& line);
    static void summariseInstructions(ImportPreview& preview);
};

}  // namespace magda
