#pragma once

#include <juce_core/juce_core.h>

#include <vector>

#include "../../core/ClipInfo.hpp"

namespace magda {

struct MidiClipImportResult {
    bool success = false;
    juce::String normalizedPayload;
    juce::String description;
    std::vector<MidiNote> notes;
    std::vector<ClipInfo::ChordAnnotation> chordAnnotations;
    bool replaceExisting = true;
    juce::StringArray warnings;
    juce::String error;
};

/**
 * @brief Clipboard/web bridge for FL-style piano-roll clip authoring.
 *
 * Exports the currently selected MIDI clip as structured JSON, creates strict
 * ChatGPT-web prompt templates, and parses the returned JSON payload back into
 * MIDI notes/chord annotations that can be applied to the clip.
 */
class MidiClipWebBridge {
  public:
    static juce::StringArray getPromptTemplateNames();

    static juce::String exportClipBrief(const ClipInfo& clip,
                                        const juce::String& goalHint = {});

    static juce::String createPrompt(const juce::String& templateName,
                                     const ClipInfo& clip,
                                     const juce::String& goalHint = {});

    static MidiClipImportResult parseClipResponse(const juce::String& input);

  private:
    static juce::String noteNameStandard(int midiNote);
};

}  // namespace magda
