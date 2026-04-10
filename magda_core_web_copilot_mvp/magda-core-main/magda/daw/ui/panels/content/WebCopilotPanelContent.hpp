#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <memory>

#include "../../../core/SelectionManager.hpp"
#include "../../../project/ProjectManager.hpp"
#include "../../../project/export/PromptTemplateGenerator.hpp"
#include "../../../project/export/ProjectBriefExporter.hpp"
#include "../../../project/import/WebCopilotImportParser.hpp"
#include "PanelContent.hpp"

namespace magda::daw::ui {

/**
 * @brief Manual ChatGPT Plus workflow panel for export/import based co-piloting.
 *
 * Personal-use Web Copilot panel: export structured briefs, generate prompt
 * templates, paste MAGDA_COMPACT_V1 / MAGDA_IMPORT_JSON_V1 back in, preview,
 * and apply with safety guards.
 */
class WebCopilotPanelContent : public PanelContent,
                               public magda::SelectionManagerListener,
                               public magda::ProjectManagerListener {
  public:
    WebCopilotPanelContent();
    ~WebCopilotPanelContent() override;

    PanelContentType getContentType() const override {
        return PanelContentType::WebCopilot;
    }

    PanelContentInfo getContentInfo() const override {
        return {PanelContentType::WebCopilot, "Web Copilot",
                "ChatGPT Plus export/import workflow", "AIChat"};
    }

    void paint(juce::Graphics& g) override;
    void resized() override;

    void onActivated() override;

    // ProjectManagerListener
    void projectOpened(const magda::ProjectInfo& info) override;
    void projectSaved(const magda::ProjectInfo& info) override;
    void projectClosed() override;

    // SelectionManagerListener
    void selectionTypeChanged(magda::SelectionType newType) override;
    void trackSelectionChanged(magda::TrackId trackId) override;
    void clipSelectionChanged(magda::ClipId clipId) override;
    void timeRangeSelectionChanged(const magda::TimeRangeSelection& selection) override;

  private:
    magda::ExportScopeMode currentScopeMode() const;
    bool shouldAutoRefreshFromSelection() const;
    void refreshExportPreview();
    void refreshPromptPreview();
    juce::String buildCurrentBrief() const;
    juce::String buildCurrentPrompt(bool includeBrief) const;
    void validateImport();
    void applyImport();
    void detectImportFormat();
    void saveCurrentExportToFile();
    void setStatus(const juce::String& text, juce::Colour colour);
    juce::String renderImportPreviewText(const magda::ImportPreview& preview) const;

    juce::Label exportLabel_;
    juce::Label promptLabel_;
    juce::Label importLabel_;
    juce::Label promptPreviewLabel_;
    juce::Label previewLabel_;
    juce::Label statusLabel_;

    juce::ComboBox briefTypeBox_;
    juce::ComboBox scopeBox_;
    juce::ComboBox promptTypeBox_;
    juce::ToggleButton selectionOnlyToggle_;
    juce::ToggleButton allowDestructiveToggle_;
    juce::ToggleButton overwriteExistingToggle_;
    juce::TextButton refreshButton_;
    juce::TextButton copyBriefButton_;
    juce::TextButton saveExportButton_;
    juce::TextButton copyPromptButton_;
    juce::TextButton copyPromptWithBriefButton_;
    juce::TextButton detectFormatButton_;
    juce::TextButton validateImportButton_;
    juce::TextButton applyImportButton_;
    juce::TextEditor goalEditor_;
    juce::TextEditor exportPreviewEditor_;
    juce::TextEditor promptPreviewEditor_;
    juce::TextEditor importEditor_;
    juce::TextEditor previewEditor_;

    magda::WebCopilotImportParser importParser_;
    magda::ImportPreview lastPreview_;
    std::unique_ptr<juce::FileChooser> saveChooser_;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(WebCopilotPanelContent)
};

}  // namespace magda::daw::ui
