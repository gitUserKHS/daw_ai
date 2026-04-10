#pragma once

#include <juce_core/juce_core.h>

#include <vector>

#include "../../audio/DrumGridPlugin.hpp"
#include "../../core/ClipInfo.hpp"

namespace magda {

struct DrumPadDescriptor {
    int noteNumber = 36;
    juce::String name;
};

struct DrumPatternImportResult {
    bool success = false;
    juce::String normalizedPayload;
    juce::String description;
    std::vector<MidiNote> notes;
    bool replaceExisting = true;
    juce::StringArray warnings;
    juce::String error;
};

/**
 * @brief Clipboard/web bridge for FL-style drum pattern authoring.
 *
 * Exports the active drum-grid clip and pad context, generates strict ChatGPT-web
 * prompt templates, and parses a returned JSON payload back into MIDI notes.
 */
class DrumPatternWebBridge {
  public:
    static juce::StringArray getPromptTemplateNames();

    static std::vector<DrumPadDescriptor> buildPadDescriptors(const daw::audio::DrumGridPlugin* plugin);

    static juce::String exportPatternBrief(const ClipInfo& clip,
                                           const daw::audio::DrumGridPlugin* plugin,
                                           const juce::String& goalHint = {});

    static juce::String createPrompt(const juce::String& templateName,
                                     const ClipInfo& clip,
                                     const daw::audio::DrumGridPlugin* plugin,
                                     const juce::String& goalHint = {});

    static DrumPatternImportResult parsePatternResponse(
        const juce::String& input,
        const std::vector<DrumPadDescriptor>& availablePads = {});

  private:
    static juce::String noteNameStandard(int midiNote);
};

}  // namespace magda
