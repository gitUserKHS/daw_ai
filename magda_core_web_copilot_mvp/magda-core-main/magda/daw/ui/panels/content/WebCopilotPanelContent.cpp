#include "WebCopilotPanelContent.hpp"

#include "../../../../agents/compact_executor.hpp"
#include "../../../../agents/dsl_interpreter.hpp"
#include "../../../project/export/ProjectBriefExporter.hpp"
#include "../../themes/DarkTheme.hpp"
#include "../../themes/FontManager.hpp"

namespace magda::daw::ui {
namespace {

ProjectBriefScopeMode scopeModeFromId(int selectedId) {
    switch (selectedId) {
        case 2:
            return ProjectBriefScopeMode::EntireProject;
        case 3:
            return ProjectBriefScopeMode::SelectedTrack;
        case 4:
            return ProjectBriefScopeMode::SelectedClip;
        case 5:
            return ProjectBriefScopeMode::TimeRange;
        case 1:
        default:
            return ProjectBriefScopeMode::Auto;
    }
}

void styleEditor(juce::TextEditor& editor, bool readOnly, bool mono = false) {
    editor.setMultiLine(true, true);
    editor.setReturnKeyStartsNewLine(true);
    editor.setReadOnly(readOnly);
    editor.setColour(juce::TextEditor::backgroundColourId,
                     magda::DarkTheme::getColour(magda::DarkTheme::SURFACE));
    editor.setColour(juce::TextEditor::outlineColourId, magda::DarkTheme::getBorderColour());
    editor.setColour(juce::TextEditor::textColourId, magda::DarkTheme::getTextColour());
    editor.setColour(juce::TextEditor::highlightColourId,
                     magda::DarkTheme::getAccentColour().withAlpha(0.35f));
    editor.setColour(juce::TextEditor::highlightedTextColourId,
                     magda::DarkTheme::getTextColour());
    editor.setColour(juce::CaretComponent::caretColourId, magda::DarkTheme::getAccentColour());
    editor.setFont(mono ? magda::FontManager::getInstance().getMonoFont(12.0f)
                        : magda::FontManager::getInstance().getUIFont(12.5f));
    editor.setBorder(juce::BorderSize<int>(8));
    editor.setPopupMenuEnabled(true);
}

void styleLabel(juce::Label& label, float size = 12.5f, bool secondary = false) {
    label.setFont(magda::FontManager::getInstance().getUIFont(size));
    label.setColour(juce::Label::textColourId,
                    secondary ? magda::DarkTheme::getSecondaryTextColour()
                              : magda::DarkTheme::getTextColour());
    label.setJustificationType(juce::Justification::centredLeft);
}

void styleButton(juce::Button& button) {
    button.setColour(juce::TextButton::buttonColourId,
                     magda::DarkTheme::getColour(magda::DarkTheme::BUTTON_NORMAL));
    button.setColour(juce::TextButton::buttonOnColourId,
                     magda::DarkTheme::getColour(magda::DarkTheme::BUTTON_ACTIVE));
    button.setColour(juce::TextButton::textColourOffId, magda::DarkTheme::getTextColour());
    button.setColour(juce::TextButton::textColourOnId, magda::DarkTheme::getTextColour());
}

void styleCombo(juce::ComboBox& box) {
    box.setColour(juce::ComboBox::backgroundColourId,
                  magda::DarkTheme::getColour(magda::DarkTheme::SURFACE));
    box.setColour(juce::ComboBox::textColourId, magda::DarkTheme::getTextColour());
    box.setColour(juce::ComboBox::outlineColourId, magda::DarkTheme::getBorderColour());
}

juce::String promptTemplateName(int id) {
    switch (id) {
        case 2:
            return "Continue Chords";
        case 3:
            return "Generate Melody";
        case 4:
            return "Generate Bassline";
        case 5:
            return "Rewrite Arrangement";
        case 6:
            return "Convert to Compact";
        case 1:
        default:
            return "Analyze Arrangement";
    }
}

}  // namespace

class WebCopilotPanelContent::ExportTab : public juce::Component {
  public:
    ExportTab() {
        styleLabel(scopeTitle_, 12.0f, true);
        scopeTitle_.setText("Current scope", juce::dontSendNotification);
        addAndMakeVisible(scopeTitle_);

        styleLabel(scopeValue_);
        scopeValue_.setText("No project context yet.", juce::dontSendNotification);
        addAndMakeVisible(scopeValue_);

        styleLabel(scopeModeLabel_, 12.0f, true);
        scopeModeLabel_.setText("Export scope", juce::dontSendNotification);
        addAndMakeVisible(scopeModeLabel_);

        scopeMode_.addItem("Auto / current selection", 1);
        scopeMode_.addItem("Entire project", 2);
        scopeMode_.addItem("Selected track(s)", 3);
        scopeMode_.addItem("Selected clip(s)", 4);
        scopeMode_.addItem("Selected time range", 5);
        scopeMode_.setSelectedId(1, juce::dontSendNotification);
        styleCombo(scopeMode_);
        addAndMakeVisible(scopeMode_);

        styleLabel(goalLabel_, 12.0f, true);
        goalLabel_.setText("Goal hint", juce::dontSendNotification);
        addAndMakeVisible(goalLabel_);

        styleEditor(goalEditor_, false, false);
        goalEditor_.setText("", juce::dontSendNotification);
        goalEditor_.setTextToShowWhenEmpty(
            "Optional: e.g. Generate an 8-bar pre-chorus that increases tension.",
            magda::DarkTheme::getSecondaryTextColour().withAlpha(0.7f));
        addAndMakeVisible(goalEditor_);

        styleButton(copyMusicBriefButton_);
        copyMusicBriefButton_.setButtonText("Copy Music Brief");
        addAndMakeVisible(copyMusicBriefButton_);

        styleButton(copyAnalysisBriefButton_);
        copyAnalysisBriefButton_.setButtonText("Copy Analysis Brief");
        addAndMakeVisible(copyAnalysisBriefButton_);

        styleButton(copySelectionBriefButton_);
        copySelectionBriefButton_.setButtonText("Copy Selection Brief");
        addAndMakeVisible(copySelectionBriefButton_);

        styleButton(copyFullJsonButton_);
        copyFullJsonButton_.setButtonText("Copy Full Project JSON");
        addAndMakeVisible(copyFullJsonButton_);

        styleLabel(previewLabel_, 12.0f, true);
        previewLabel_.setText("Export preview", juce::dontSendNotification);
        addAndMakeVisible(previewLabel_);

        styleEditor(previewEditor_, true, true);
        addAndMakeVisible(previewEditor_);
    }

    void resized() override {
        auto area = getLocalBounds().reduced(10);
        auto row = area.removeFromTop(18);
        scopeTitle_.setBounds(row.removeFromLeft(90));
        scopeValue_.setBounds(row);
        area.removeFromTop(6);

        row = area.removeFromTop(24);
        scopeModeLabel_.setBounds(row.removeFromLeft(90));
        scopeMode_.setBounds(row);
        area.removeFromTop(6);

        goalLabel_.setBounds(area.removeFromTop(18));
        goalEditor_.setBounds(area.removeFromTop(60));
        area.removeFromTop(8);

        row = area.removeFromTop(28);
        copyMusicBriefButton_.setBounds(row.removeFromLeft(row.getWidth() / 2).reduced(0, 0));
        copyAnalysisBriefButton_.setBounds(row.reduced(6, 0));
        area.removeFromTop(6);

        row = area.removeFromTop(28);
        copySelectionBriefButton_.setBounds(row.removeFromLeft(row.getWidth() / 2).reduced(0, 0));
        copyFullJsonButton_.setBounds(row.reduced(6, 0));
        area.removeFromTop(8);

        previewLabel_.setBounds(area.removeFromTop(18));
        previewEditor_.setBounds(area);
    }

    juce::Label scopeTitle_;
    juce::Label scopeValue_;
    juce::Label scopeModeLabel_;
    juce::ComboBox scopeMode_;
    juce::Label goalLabel_;
    juce::TextEditor goalEditor_;
    juce::TextButton copyMusicBriefButton_;
    juce::TextButton copyAnalysisBriefButton_;
    juce::TextButton copySelectionBriefButton_;
    juce::TextButton copyFullJsonButton_;
    juce::Label previewLabel_;
    juce::TextEditor previewEditor_;
};

class WebCopilotPanelContent::PromptTab : public juce::Component {
  public:
    PromptTab() {
        styleLabel(templateLabel_, 12.0f, true);
        templateLabel_.setText("Prompt template", juce::dontSendNotification);
        addAndMakeVisible(templateLabel_);

        templateBox_.addItem("Analyze Arrangement", 1);
        templateBox_.addItem("Continue Chords", 2);
        templateBox_.addItem("Generate Melody", 3);
        templateBox_.addItem("Generate Bassline", 4);
        templateBox_.addItem("Rewrite Arrangement", 5);
        templateBox_.addItem("Convert to Compact", 6);
        templateBox_.setSelectedId(1, juce::dontSendNotification);
        styleCombo(templateBox_);
        addAndMakeVisible(templateBox_);

        styleLabel(briefLabel_, 12.0f, true);
        briefLabel_.setText("Brief source", juce::dontSendNotification);
        addAndMakeVisible(briefLabel_);

        briefBox_.addItem("Music brief", 1);
        briefBox_.addItem("Analysis brief", 2);
        briefBox_.addItem("Selection brief", 3);
        briefBox_.setSelectedId(1, juce::dontSendNotification);
        styleCombo(briefBox_);
        addAndMakeVisible(briefBox_);

        styleButton(copyPromptButton_);
        copyPromptButton_.setButtonText("Copy Prompt Only");
        addAndMakeVisible(copyPromptButton_);

        styleButton(copyPromptAndBriefButton_);
        copyPromptAndBriefButton_.setButtonText("Copy Prompt + Brief");
        addAndMakeVisible(copyPromptAndBriefButton_);

        styleLabel(previewLabel_, 12.0f, true);
        previewLabel_.setText("Prompt preview", juce::dontSendNotification);
        addAndMakeVisible(previewLabel_);

        styleEditor(previewEditor_, true, true);
        addAndMakeVisible(previewEditor_);
    }

    void resized() override {
        auto area = getLocalBounds().reduced(10);
        auto row = area.removeFromTop(24);
        templateLabel_.setBounds(row.removeFromLeft(100));
        templateBox_.setBounds(row);
        area.removeFromTop(6);

        row = area.removeFromTop(24);
        briefLabel_.setBounds(row.removeFromLeft(100));
        briefBox_.setBounds(row);
        area.removeFromTop(8);

        row = area.removeFromTop(28);
        copyPromptButton_.setBounds(row.removeFromLeft(row.getWidth() / 2).reduced(0, 0));
        copyPromptAndBriefButton_.setBounds(row.reduced(6, 0));
        area.removeFromTop(8);

        previewLabel_.setBounds(area.removeFromTop(18));
        previewEditor_.setBounds(area);
    }

    juce::Label templateLabel_;
    juce::ComboBox templateBox_;
    juce::Label briefLabel_;
    juce::ComboBox briefBox_;
    juce::TextButton copyPromptButton_;
    juce::TextButton copyPromptAndBriefButton_;
    juce::Label previewLabel_;
    juce::TextEditor previewEditor_;
};

class WebCopilotPanelContent::ImportTab : public juce::Component {
  public:
    ImportTab() {
        styleLabel(inputLabel_, 12.0f, true);
        inputLabel_.setText("Paste ChatGPT output", juce::dontSendNotification);
        addAndMakeVisible(inputLabel_);

        styleEditor(inputEditor_, false, true);
        inputEditor_.setTextToShowWhenEmpty(
            "Paste MAGDA_COMPACT_V1, MAGDA_IMPORT_JSON_V1, or advanced DSL here.",
            magda::DarkTheme::getSecondaryTextColour().withAlpha(0.7f));
        addAndMakeVisible(inputEditor_);

        styleButton(detectButton_);
        detectButton_.setButtonText("Detect");
        addAndMakeVisible(detectButton_);

        styleButton(validateButton_);
        validateButton_.setButtonText("Validate");
        addAndMakeVisible(validateButton_);

        styleButton(previewButton_);
        previewButton_.setButtonText("Preview");
        addAndMakeVisible(previewButton_);

        styleButton(applyButton_);
        applyButton_.setButtonText("Apply");
        addAndMakeVisible(applyButton_);

        allowAdvancedToggle_.setButtonText("Allow destructive / raw DSL apply");
        allowAdvancedToggle_.setColour(juce::ToggleButton::textColourId,
                                       magda::DarkTheme::getTextColour());
        addAndMakeVisible(allowAdvancedToggle_);

        styleLabel(statusLabel_);
        statusLabel_.setText("Idle.", juce::dontSendNotification);
        addAndMakeVisible(statusLabel_);
    }

    void resized() override {
        auto area = getLocalBounds().reduced(10);
        inputLabel_.setBounds(area.removeFromTop(18));
        inputEditor_.setBounds(area.removeFromTop(getHeight() / 2).reduced(0, 4));
        area.removeFromTop(4);

        auto row = area.removeFromTop(28);
        auto w = row.getWidth() / 4;
        detectButton_.setBounds(row.removeFromLeft(w).reduced(0, 0));
        validateButton_.setBounds(row.removeFromLeft(w).reduced(6, 0));
        previewButton_.setBounds(row.removeFromLeft(w).reduced(6, 0));
        applyButton_.setBounds(row.reduced(6, 0));
        area.removeFromTop(8);

        allowAdvancedToggle_.setBounds(area.removeFromTop(24));
        area.removeFromTop(6);
        statusLabel_.setBounds(area.removeFromTop(36));
    }

    juce::Label inputLabel_;
    juce::TextEditor inputEditor_;
    juce::TextButton detectButton_;
    juce::TextButton validateButton_;
    juce::TextButton previewButton_;
    juce::TextButton applyButton_;
    juce::ToggleButton allowAdvancedToggle_;
    juce::Label statusLabel_;
};

class WebCopilotPanelContent::PreviewTab : public juce::Component {
  public:
    PreviewTab() {
        styleLabel(previewLabel_, 12.0f, true);
        previewLabel_.setText("Validation and change preview", juce::dontSendNotification);
        addAndMakeVisible(previewLabel_);

        styleEditor(previewEditor_, true, true);
        addAndMakeVisible(previewEditor_);
    }

    void resized() override {
        auto area = getLocalBounds().reduced(10);
        previewLabel_.setBounds(area.removeFromTop(18));
        area.removeFromTop(6);
        previewEditor_.setBounds(area);
    }

    juce::Label previewLabel_;
    juce::TextEditor previewEditor_;
};

WebCopilotPanelContent::WebCopilotPanelContent() {
    setName("Web Copilot");

    tabs_ = std::make_unique<juce::TabbedComponent>(juce::TabbedButtonBar::TabsAtTop);
    tabs_->setTabBarDepth(28);
    addAndMakeVisible(*tabs_);

    exportTab_ = std::make_unique<ExportTab>();
    promptTab_ = std::make_unique<PromptTab>();
    importTab_ = std::make_unique<ImportTab>();
    previewTab_ = std::make_unique<PreviewTab>();

    tabs_->addTab("Export", magda::DarkTheme::getColour(magda::DarkTheme::PANEL_BACKGROUND),
                  exportTab_.get(), false);
    tabs_->addTab("Prompt", magda::DarkTheme::getColour(magda::DarkTheme::PANEL_BACKGROUND),
                  promptTab_.get(), false);
    tabs_->addTab("Import", magda::DarkTheme::getColour(magda::DarkTheme::PANEL_BACKGROUND),
                  importTab_.get(), false);
    tabs_->addTab("Preview", magda::DarkTheme::getColour(magda::DarkTheme::PANEL_BACKGROUND),
                  previewTab_.get(), false);

    exportTab_->copyMusicBriefButton_.onClick = [this]() {
        exportPreviewMode_ = ExportPreviewMode::MusicBrief;
        refreshExportPreview(true);
    };
    exportTab_->copyAnalysisBriefButton_.onClick = [this]() {
        exportPreviewMode_ = ExportPreviewMode::AnalysisBrief;
        refreshExportPreview(true);
    };
    exportTab_->copySelectionBriefButton_.onClick = [this]() {
        exportPreviewMode_ = ExportPreviewMode::SelectionBrief;
        refreshExportPreview(true);
    };
    exportTab_->copyFullJsonButton_.onClick = [this]() {
        exportPreviewMode_ = ExportPreviewMode::FullProjectJson;
        refreshExportPreview(true);
    };
    exportTab_->scopeMode_.onChange = [this]() {
        refreshScopeLabel();
        refreshExportPreview(false);
        generatePromptPreview();
    };
    exportTab_->goalEditor_.onTextChange = [this]() {
        refreshExportPreview(false);
        generatePromptPreview();
    };

    promptTab_->templateBox_.onChange = [this]() { generatePromptPreview(); };
    promptTab_->briefBox_.onChange = [this]() { generatePromptPreview(); };
    promptTab_->copyPromptButton_.onClick = [this]() {
        auto prompt = buildPromptFromCurrentSettings(false);
        juce::SystemClipboard::copyTextToClipboard(prompt);
        lastPromptText_ = prompt;
        promptTab_->previewEditor_.setText(prompt, juce::dontSendNotification);
    };
    promptTab_->copyPromptAndBriefButton_.onClick = [this]() {
        auto prompt = buildPromptFromCurrentSettings(true);
        juce::SystemClipboard::copyTextToClipboard(prompt);
        lastPromptText_ = prompt;
        promptTab_->previewEditor_.setText(prompt, juce::dontSendNotification);
    };

    importTab_->detectButton_.onClick = [this]() { validateImport(false); };
    importTab_->validateButton_.onClick = [this]() { validateImport(false); };
    importTab_->previewButton_.onClick = [this]() { validateImport(true); };
    importTab_->applyButton_.onClick = [this]() { applyImport(); };

    SelectionManager::getInstance().addListener(this);
    ProjectManager::getInstance().addListener(this);

    refreshScopeLabel();
    refreshExportPreview(false);
    generatePromptPreview();
    updatePreviewEditor();
}

WebCopilotPanelContent::~WebCopilotPanelContent() {
    ProjectManager::getInstance().removeListener(this);
    SelectionManager::getInstance().removeListener(this);
}

void WebCopilotPanelContent::paint(juce::Graphics& g) {
    g.fillAll(magda::DarkTheme::getPanelBackgroundColour());
}

void WebCopilotPanelContent::resized() {
    if (tabs_)
        tabs_->setBounds(getLocalBounds());
}

void WebCopilotPanelContent::onActivated() {
    refreshScopeLabel();
    refreshExportPreview(false);
    generatePromptPreview();
}

void WebCopilotPanelContent::onDeactivated() {}

void WebCopilotPanelContent::selectionTypeChanged(magda::SelectionType /*newType*/) {
    refreshScopeLabel();
    refreshExportPreview(false);
    generatePromptPreview();
}

void WebCopilotPanelContent::trackSelectionChanged(magda::TrackId /*trackId*/) {
    refreshScopeLabel();
    refreshExportPreview(false);
    generatePromptPreview();
}

void WebCopilotPanelContent::clipSelectionChanged(magda::ClipId /*clipId*/) {
    refreshScopeLabel();
    refreshExportPreview(false);
    generatePromptPreview();
}

void WebCopilotPanelContent::projectOpened(const magda::ProjectInfo& /*info*/) {
    refreshScopeLabel();
    refreshExportPreview(false);
    generatePromptPreview();
}

void WebCopilotPanelContent::projectClosed() {
    refreshScopeLabel();
    lastBriefText_.clear();
    lastPromptText_.clear();
    lastPreview_ = {};
    refreshExportPreview(false);
    generatePromptPreview();
    updatePreviewEditor();
}

juce::String WebCopilotPanelContent::currentScopeDescription() const {
    auto& projectManager = ProjectManager::getInstance();
    auto& selection = SelectionManager::getInstance();
    juce::StringArray parts;

    if (projectManager.hasOpenProject())
        parts.add("Project: " + projectManager.getProjectName());
    else
        parts.add("No project open");

    if (selection.hasTimeRangeSelection()) {
        const auto& range = selection.getTimeRangeSelection();
        parts.add("Time range selected across " + juce::String(static_cast<int>(range.trackIds.size())) +
                  " track(s)");
    } else if (selection.getSelectedClipCount() > 1) {
        parts.add(juce::String(static_cast<int>(selection.getSelectedClipCount())) +
                  " clips selected");
    } else if (selection.getSelectedClip() != INVALID_CLIP_ID) {
        parts.add("One clip selected");
    } else if (selection.getSelectedTrackCount() > 1) {
        parts.add(juce::String(static_cast<int>(selection.getSelectedTrackCount())) +
                  " tracks selected");
    } else if (selection.getSelectedTrack() != INVALID_TRACK_ID) {
        parts.add("One track selected");
    } else {
        parts.add("Using whole-project context");
    }

    return parts.joinIntoString(" | ");
}

void WebCopilotPanelContent::refreshScopeLabel() {
    if (exportTab_)
        exportTab_->scopeValue_.setText(currentScopeDescription(), juce::dontSendNotification);
}

juce::String WebCopilotPanelContent::buildExportPayload(ExportPreviewMode mode) const {
    if (!ProjectManager::getInstance().hasOpenProject())
        return {};

    ProjectBriefExportOptions options;
    options.scopeMode = scopeModeFromId(exportTab_->scopeMode_.getSelectedId());
    options.goalHint = exportTab_->goalEditor_.getText().trim();

    switch (mode) {
        case ExportPreviewMode::MusicBrief:
            return ProjectBriefExporter::exportMusicBrief(options);
        case ExportPreviewMode::AnalysisBrief:
            return ProjectBriefExporter::exportAnalysisBrief(options);
        case ExportPreviewMode::SelectionBrief:
            return ProjectBriefExporter::exportSelectionBrief(options);
        case ExportPreviewMode::FullProjectJson:
            return ProjectBriefExporter::exportFullProjectJson();
    }

    return {};
}

void WebCopilotPanelContent::refreshExportPreview(bool copyToClipboard) {
    auto exportText = buildExportPayload(exportPreviewMode_);
    auto canCopy = exportText.isNotEmpty();
    if (!canCopy)
        exportText = "Open or create a project to preview web copilot exports.";

    lastBriefText_ = exportText;
    exportTab_->previewEditor_.setText(exportText, juce::dontSendNotification);
    if (copyToClipboard && canCopy)
        juce::SystemClipboard::copyTextToClipboard(exportText);
}

juce::String WebCopilotPanelContent::buildPromptFromCurrentSettings(bool includeBrief) const {
    auto templateId = promptTab_->templateBox_.getSelectedId();
    auto briefChoice = promptTab_->briefBox_.getSelectedId();

    juce::String briefText;

    switch (briefChoice) {
        case 2:
            briefText = buildExportPayload(ExportPreviewMode::AnalysisBrief);
            break;
        case 3:
            briefText = buildExportPayload(ExportPreviewMode::SelectionBrief);
            break;
        case 1:
        default:
            briefText = buildExportPayload(ExportPreviewMode::MusicBrief);
            break;
    }
    if (briefText.isEmpty())
        briefText = "Open or create a project to generate a matching brief.";

    juce::String prompt;
    switch (templateId) {
        case 2:
            prompt =
                "Read the project brief and continue the harmonic idea.\n"
                "Output strictly in MAGDA_COMPACT_V1 format.\n"
                "Do not explain your reasoning.\n"
                "Generate 4 to 8 bars of chord material that fits the existing style.\n"
                "Preserve the current genre and groove.\n"
                "Use TRACK/CLIP/CHORD lines only when possible.";
            break;
        case 3:
            prompt =
                "Read the project brief and write a playable melody that fits the context.\n"
                "Output strictly in MAGDA_COMPACT_V1 format.\n"
                "No explanation, no markdown, no commentary.\n"
                "Prefer NOTE lines, with a CLIP line before them if needed.\n"
                "Keep the melody singable and rhythmically clear.";
            break;
        case 4:
            prompt =
                "Read the project brief and generate a supportive bassline.\n"
                "Output strictly in MAGDA_COMPACT_V1 format.\n"
                "No explanation.\n"
                "Prefer NOTE lines targeting the bass track.\n"
                "Lock to the existing chords and groove.";
            break;
        case 5:
            prompt =
                "Analyze the current arrangement and suggest a stronger structure.\n"
                "Output strictly in MAGDA_COMPACT_V1 format if you propose executable changes.\n"
                "If analysis is needed first, put the analysis first, then a second code block in MAGDA_COMPACT_V1.\n"
                "Avoid destructive edits unless they are clearly labeled.";
            break;
        case 6:
            prompt =
                "Convert the requested musical idea into MAGDA_COMPACT_V1.\n"
                "Rules:\n"
                "- Start with MAGDA_COMPACT_V1\n"
                "- Use TRACK, CLIP, CHORD, NOTE, FX, SET, ARP only\n"
                "- No markdown fences\n"
                "- No explanation text\n"
                "- Reference tracks using TRACK \"Name\" or @Name syntax only when necessary";
            break;
        case 1:
        default:
            prompt =
                "Analyze the arrangement in the brief below.\n"
                "Focus on section density, missing musical roles, weak transitions, and opportunities for variation.\n"
                "Write concise bullet points.\n"
                "Do not output executable commands unless I ask for them afterwards.";
            break;
    }

    if (includeBrief) {
        prompt << "\n\nProject brief:\n" << briefText;
    }
    return prompt;
}

void WebCopilotPanelContent::generatePromptPreview() {
    auto prompt = buildPromptFromCurrentSettings(false);
    lastPromptText_ = prompt;
    promptTab_->previewEditor_.setText(prompt, juce::dontSendNotification);
}

void WebCopilotPanelContent::setImportStatus(const juce::String& text, juce::Colour colour) {
    importTab_->statusLabel_.setText(text, juce::dontSendNotification);
    importTab_->statusLabel_.setColour(juce::Label::textColourId, colour);
}

void WebCopilotPanelContent::validateImport(bool switchToPreviewTab) {
    lastPreview_ = parser_.parse(importTab_->inputEditor_.getText());
    updatePreviewEditor();

    if (lastPreview_.valid) {
        juce::String status = "Detected " + lastPreview_.detectedFormatName;
        if (lastPreview_.warning.isNotEmpty())
            status << " - " << lastPreview_.warning;
        setImportStatus(status, magda::DarkTheme::getColour(magda::DarkTheme::STATUS_SUCCESS));
        if (switchToPreviewTab && tabs_)
            tabs_->setCurrentTabIndex(3);
    } else {
        auto message = lastPreview_.error.isNotEmpty() ? lastPreview_.error : "Import payload is invalid.";
        setImportStatus(message, magda::DarkTheme::getColour(magda::DarkTheme::STATUS_ERROR));
        if (switchToPreviewTab && tabs_)
            tabs_->setCurrentTabIndex(3);
    }
}

void WebCopilotPanelContent::updatePreviewEditor() {
    juce::StringArray lines;
    if (!lastPreview_.detectedFormatName.isEmpty())
        lines.add("Format: " + lastPreview_.detectedFormatName);
    if (lastPreview_.error.isNotEmpty())
        lines.add("Error: " + lastPreview_.error);
    if (lastPreview_.warning.isNotEmpty())
        lines.add("Warning: " + lastPreview_.warning);
    if (lastPreview_.valid) {
        lines.add("Summary:");
        if (lastPreview_.trackCreates > 0)
            lines.add("- Tracks to create: " + juce::String(lastPreview_.trackCreates));
        if (lastPreview_.clipCreates > 0)
            lines.add("- Clips to create: " + juce::String(lastPreview_.clipCreates));
        if (lastPreview_.chordAdds > 0)
            lines.add("- Chords to add: " + juce::String(lastPreview_.chordAdds));
        if (lastPreview_.noteAdds > 0)
            lines.add("- Notes to add: " + juce::String(lastPreview_.noteAdds));
        if (lastPreview_.fxAdds > 0)
            lines.add("- FX to add: " + juce::String(lastPreview_.fxAdds));
        if (lastPreview_.destructive)
            lines.add("- Contains destructive or advanced operations.");
        lines.add(juce::String());
        lines.addArray(lastPreview_.summaryLines);
    }

    auto previewText = lines.joinIntoString("\n");
    if (previewText.isEmpty())
        previewText = "Validate some pasted output to see a preview here.";
    previewTab_->previewEditor_.setText(previewText, juce::dontSendNotification);
}

void WebCopilotPanelContent::applyImport() {
    validateImport(false);
    if (!lastPreview_.valid)
        return;

    if ((lastPreview_.destructive || lastPreview_.format == WebCopilotFormat::MagdaDslV1) &&
        !importTab_->allowAdvancedToggle_.getToggleState()) {
        setImportStatus("Enable 'Allow destructive / raw DSL apply' before applying this payload.",
                        magda::DarkTheme::getColour(magda::DarkTheme::STATUS_WARNING));
        return;
    }

    if (lastPreview_.format == WebCopilotFormat::MagdaDslV1) {
        magda::dsl::Interpreter interpreter;
        if (!interpreter.execute(lastPreview_.rawDsl.toRawUTF8())) {
            setImportStatus("DSL execution failed: " + juce::String(interpreter.getError()),
                            magda::DarkTheme::getColour(magda::DarkTheme::STATUS_ERROR));
            previewTab_->previewEditor_.setText(
                previewTab_->previewEditor_.getText() + "\n\nExecution error:\n" +
                    juce::String(interpreter.getError()),
                juce::dontSendNotification);
            if (tabs_)
                tabs_->setCurrentTabIndex(3);
            return;
        }

        setImportStatus("DSL applied successfully.",
                        magda::DarkTheme::getColour(magda::DarkTheme::STATUS_SUCCESS));
        previewTab_->previewEditor_.setText(previewTab_->previewEditor_.getText() +
                                                "\n\nExecution results:\n" +
                                                interpreter.getResults(),
                                            juce::dontSendNotification);
        if (tabs_)
            tabs_->setCurrentTabIndex(3);
        return;
    }

    CompactExecutor executor;
    if (!executor.execute(lastPreview_.instructions)) {
        setImportStatus("Apply failed: " + executor.getError(),
                        magda::DarkTheme::getColour(magda::DarkTheme::STATUS_ERROR));
        previewTab_->previewEditor_.setText(previewTab_->previewEditor_.getText() +
                                                "\n\nExecution results:\n" +
                                                executor.getResults(),
                                            juce::dontSendNotification);
        if (tabs_)
            tabs_->setCurrentTabIndex(3);
        return;
    }

    setImportStatus("Import applied successfully.",
                    magda::DarkTheme::getColour(magda::DarkTheme::STATUS_SUCCESS));
    previewTab_->previewEditor_.setText(previewTab_->previewEditor_.getText() +
                                            "\n\nExecution results:\n" +
                                            executor.getResults(),
                                        juce::dontSendNotification);
    if (tabs_)
        tabs_->setCurrentTabIndex(3);
}

}  // namespace magda::daw::ui
