#pragma once

#include <juce_core/juce_core.h>

namespace magda {

class PromptTemplateGenerator {
  public:
    static juce::StringArray getTemplateNames();
    static juce::String createPrompt(const juce::String& templateName,
                                     const juce::String& briefText = {});
};

}  // namespace magda
