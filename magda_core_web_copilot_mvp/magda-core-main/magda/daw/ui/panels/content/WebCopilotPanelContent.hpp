#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include "../../../core/SelectionManager.hpp"
#include "../../../project/ProjectManager.hpp"
#include "../../../project/import/WebCopilotImportParser.hpp"
#include "PanelContent.hpp"

namespace magda::daw::ui {

/**
 * @brief Human-in-the-loop ChatGPT web workflow panel.
 *
 * Lets the user export structured briefs, copy prompt templates, paste web output,
 * validate it, preview the changes, and apply them safely.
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
                "ChatGPT Plus web export/import workflow", "WebCopilot"};
    }

    void paint(juce::Graphics& g) override;
    void resized() override;

    void onActivated() override;
    void onDeactivated() override;

    // SelectionManagerListener
    void selectionTypeChanged(magda::SelectionType newType) override;
    void trackSelectionChanged(magda::TrackId trackId) override;
    void clipSelectionChanged(magda::ClipId clipId) override;

    // ProjectManagerListener
    void projectOpened(const magda::ProjectInfo& info) override;
    void projectClosed() override;

  private:
    enum class ExportPreviewMode {
        MusicBrief,
        AnalysisBrief,
        SelectionBrief,
        FullProjectJson
    };

    class ExportTab;
    class PromptTab;
    class ImportTab;
    class PreviewTab;

    std::unique_ptr<juce::TabbedComponent> tabs_;
    std::unique_ptr<ExportTab> exportTab_;
    std::unique_ptr<PromptTab> promptTab_;
    std::unique_ptr<ImportTab> importTab_;
    std::unique_ptr<PreviewTab> previewTab_;

    magda::WebCopilotImportParser parser_;
    magda::ImportPreview lastPreview_;
    juce::String lastBriefText_;
    juce::String lastPromptText_;
    ExportPreviewMode exportPreviewMode_ = ExportPreviewMode::MusicBrief;

    void refreshScopeLabel();
    juce::String currentScopeDescription() const;
    juce::String buildExportPayload(ExportPreviewMode mode) const;
    void refreshExportPreview(bool copyToClipboard);

    void generatePromptPreview();
    juce::String buildPromptFromCurrentSettings(bool includeBrief) const;

    void validateImport(bool switchToPreviewTab);
    void applyImport();
    void updatePreviewEditor();
    void setImportStatus(const juce::String& text, juce::Colour colour);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(WebCopilotPanelContent)
};

}  // namespace magda::daw::ui
