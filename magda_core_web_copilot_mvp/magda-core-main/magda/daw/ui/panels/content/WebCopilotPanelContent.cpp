#include "WebCopilotPanelContent.hpp"

#include "../../themes/DarkTheme.hpp"
#include "../../themes/FontManager.hpp"

namespace magda::daw::ui {
namespace {

void setupSectionLabel(juce::Label& label, const juce::String& text) {
    label.setText(text, juce::dontSendNotification);
    label.setJustificationType(juce::Justification::centredLeft);
    label.setFont(FontManager::getInstance().getUIFont(13.0f).boldened());
    label.setColour(juce::Label::textColourId, DarkTheme::getTextColour());
}

void setupSmallButton(juce::TextButton& button) {
    button.setTriggeredOnMouseDown(false);
}

void setupEditor(juce::TextEditor& editor, bool readOnly) {
    editor.setMultiLine(true);
    editor.setReturnKeyStartsNewLine(true);
    editor.setReadOnly(readOnly);
    editor.setScrollbarsShown(true);
    editor.setPopupMenuEnabled(true);
    editor.setFont(FontManager::getInstance().getMonoFont(12.0f));
    editor.setColour(juce::TextEditor::backgroundColourId,
                     DarkTheme::getPanelBackgroundColour().darker(0.05f));
    editor.setColour(juce::TextEditor::textColourId, DarkTheme::getTextColour());
    editor.setColour(juce::TextEditor::outlineColourId, DarkTheme::getBorderColour());
    editor.setColour(juce::TextEditor::focusedOutlineColourId, DarkTheme::getAccentColour());
}

magda::ExportScopeMode comboIdToScopeMode(int id) {
    switch (id) {
        case 2:
            return magda::ExportScopeMode::CurrentSelection;
        case 3:
            return magda::ExportScopeMode::SelectedTracks;
        case 4:
            return magda::ExportScopeMode::SelectedClips;
        case 5:
            return magda::ExportScopeMode::SelectedBars;
        case 1:
        default:
            return magda::ExportScopeMode::EntireProject;
    }
}

juce::String suggestedExtensionForBriefId(int briefId) {
    return briefId == 4 ? ".json" : ".txt";
}

juce::String suggestedWildcardForBriefId(int briefId) {
    return briefId == 4 ? "*.json" : "*.txt";
}

}  // namespace

WebCopilotPanelContent::WebCopilotPanelContent() {
    setName("Web Copilot");

    setupSectionLabel(exportLabel_, "Export");
    setupSectionLabel(promptLabel_, "Prompt");
    setupSectionLabel(importLabel_, "Import");
    setupSectionLabel(promptPreviewLabel_, "Prompt Preview");
    setupSectionLabel(previewLabel_, "Preview / Result");

    briefTypeBox_.addItem("Music Brief", 1);
    briefTypeBox_.addItem("Analysis Brief", 2);
    briefTypeBox_.addItem("Selection Brief", 3);
    briefTypeBox_.addItem("Full Project JSON", 4);
    briefTypeBox_.setSelectedId(1, juce::dontSendNotification);
    briefTypeBox_.onChange = [this]() {
        refreshExportPreview();
    };

    scopeBox_.addItem("Entire Project", 1);
    scopeBox_.addItem("Current Selection", 2);
    scopeBox_.addItem("Selected Tracks", 3);
    scopeBox_.addItem("Selected Clips", 4);
    scopeBox_.addItem("Selected Bars", 5);
    scopeBox_.setSelectedId(1, juce::dontSendNotification);
    scopeBox_.onChange = [this]() {
        refreshExportPreview();
    };

    const auto promptNames = magda::PromptTemplateGenerator::getTemplateNames();
    for (int i = 0; i < promptNames.size(); ++i)
        promptTypeBox_.addItem(promptNames[i], i + 1);
    promptTypeBox_.setSelectedId(1, juce::dontSendNotification);
    promptTypeBox_.onChange = [this]() {
        refreshPromptPreview();
    };

    selectionOnlyToggle_.setButtonText("Auto use selection");
    selectionOnlyToggle_.setToggleState(false, juce::dontSendNotification);
    selectionOnlyToggle_.onClick = [this]() {
        refreshExportPreview();
    };

    allowDestructiveToggle_.setButtonText("Allow destructive apply");
    overwriteExistingToggle_.setButtonText("Overwrite overlapping clips");

    refreshButton_.setButtonText("Refresh");
    copyBriefButton_.setButtonText("Copy Brief");
    saveExportButton_.setButtonText("Save Export");
    copyPromptButton_.setButtonText("Copy Prompt");
    copyPromptWithBriefButton_.setButtonText("Copy Prompt + Brief");
    detectFormatButton_.setButtonText("Detect Format");
    validateImportButton_.setButtonText("Validate");
    applyImportButton_.setButtonText("Apply");

    for (auto* button : {&refreshButton_, &copyBriefButton_, &saveExportButton_,
                         &copyPromptButton_, &copyPromptWithBriefButton_,
                         &detectFormatButton_, &validateImportButton_,
                         &applyImportButton_}) {
        setupSmallButton(*button);
        addAndMakeVisible(*button);
    }

    refreshButton_.onClick = [this]() {
        refreshExportPreview();
    };
    copyBriefButton_.onClick = [this]() {
        auto text = buildCurrentBrief();
        juce::SystemClipboard::copyTextToClipboard(text);
        setStatus("Brief copied to clipboard.", DarkTheme::getAccentColour());
    };
    saveExportButton_.onClick = [this]() {
        saveCurrentExportToFile();
    };
    copyPromptButton_.onClick = [this]() {
        auto text = buildCurrentPrompt(false);
        juce::SystemClipboard::copyTextToClipboard(text);
        setStatus("Prompt copied to clipboard.", DarkTheme::getAccentColour());
    };
    copyPromptWithBriefButton_.onClick = [this]() {
        auto text = buildCurrentPrompt(true);
        juce::SystemClipboard::copyTextToClipboard(text);
        setStatus("Prompt + brief copied to clipboard.", DarkTheme::getAccentColour());
    };
    detectFormatButton_.onClick = [this]() {
        detectImportFormat();
    };
    validateImportButton_.onClick = [this]() {
        validateImport();
    };
    applyImportButton_.onClick = [this]() {
        applyImport();
    };
    applyImportButton_.setEnabled(false);

    goalEditor_.setMultiLine(false);
    goalEditor_.setReturnKeyStartsNewLine(false);
    goalEditor_.setFont(FontManager::getInstance().getUIFont(12.0f));
    goalEditor_.setTextToShowWhenEmpty(
        "Optional goal hint (e.g. Generate an 8-bar pre-chorus)",
        DarkTheme::getSecondaryTextColour());
    goalEditor_.onTextChange = [this]() {
        refreshExportPreview();
    };

    setupEditor(exportPreviewEditor_, true);
    setupEditor(promptPreviewEditor_, true);
    setupEditor(importEditor_, false);
    setupEditor(previewEditor_, true);
    importEditor_.setTextToShowWhenEmpty(
        "Paste ChatGPT output here. Recommended: MAGDA_COMPACT_V1 or MAGDA_IMPORT_JSON_V1",
        DarkTheme::getSecondaryTextColour());

    statusLabel_.setJustificationType(juce::Justification::centredLeft);
    statusLabel_.setFont(FontManager::getInstance().getUIFont(12.0f));
    statusLabel_.setColour(juce::Label::textColourId, DarkTheme::getSecondaryTextColour());

    for (auto* component : {static_cast<juce::Component*>(&exportLabel_),
                            static_cast<juce::Component*>(&promptLabel_),
                            static_cast<juce::Component*>(&importLabel_),
                            static_cast<juce::Component*>(&promptPreviewLabel_),
                            static_cast<juce::Component*>(&previewLabel_),
                            static_cast<juce::Component*>(&statusLabel_),
                            static_cast<juce::Component*>(&briefTypeBox_),
                            static_cast<juce::Component*>(&scopeBox_),
                            static_cast<juce::Component*>(&promptTypeBox_),
                            static_cast<juce::Component*>(&selectionOnlyToggle_),
                            static_cast<juce::Component*>(&allowDestructiveToggle_),
                            static_cast<juce::Component*>(&overwriteExistingToggle_),
                            static_cast<juce::Component*>(&goalEditor_),
                            static_cast<juce::Component*>(&exportPreviewEditor_),
                            static_cast<juce::Component*>(&promptPreviewEditor_),
                            static_cast<juce::Component*>(&importEditor_),
                            static_cast<juce::Component*>(&previewEditor_)}) {
        addAndMakeVisible(*component);
    }

    magda::SelectionManager::getInstance().addListener(this);
    magda::ProjectManager::getInstance().addListener(this);

    refreshExportPreview();
    setStatus("Ready for ChatGPT Plus export/import workflow.",
              DarkTheme::getSecondaryTextColour());
}

WebCopilotPanelContent::~WebCopilotPanelContent() {
    magda::SelectionManager::getInstance().removeListener(this);
    magda::ProjectManager::getInstance().removeListener(this);
}

void WebCopilotPanelContent::paint(juce::Graphics& g) {
    g.fillAll(DarkTheme::getPanelBackgroundColour());
    g.setColour(DarkTheme::getBorderColour());
    g.drawRect(getLocalBounds());
}

void WebCopilotPanelContent::resized() {
    auto area = getLocalBounds().reduced(8);

    auto exportRow = area.removeFromTop(26);
    exportLabel_.setBounds(exportRow.removeFromLeft(56));
    briefTypeBox_.setBounds(exportRow.removeFromLeft(150));
    scopeBox_.setBounds(exportRow.removeFromLeft(145));
    refreshButton_.setBounds(exportRow.removeFromLeft(80).reduced(2, 0));
    copyBriefButton_.setBounds(exportRow.removeFromLeft(95).reduced(2, 0));
    saveExportButton_.setBounds(exportRow.removeFromLeft(100).reduced(2, 0));

    auto goalRow = area.removeFromTop(26);
    selectionOnlyToggle_.setBounds(goalRow.removeFromLeft(160));
    goalEditor_.setBounds(goalRow);
    area.removeFromTop(4);

    auto exportArea = area.removeFromTop(juce::jmax(110, getHeight() / 5));
    exportPreviewEditor_.setBounds(exportArea);
    area.removeFromTop(8);

    auto promptRow = area.removeFromTop(26);
    promptLabel_.setBounds(promptRow.removeFromLeft(56));
    promptTypeBox_.setBounds(promptRow.removeFromLeft(220));
    copyPromptButton_.setBounds(promptRow.removeFromLeft(95).reduced(2, 0));
    copyPromptWithBriefButton_.setBounds(promptRow.removeFromLeft(130).reduced(2, 0));
    area.removeFromTop(4);

    auto promptPreviewLabelRow = area.removeFromTop(22);
    promptPreviewLabel_.setBounds(promptPreviewLabelRow);
    area.removeFromTop(4);

    auto promptPreviewArea = area.removeFromTop(juce::jmax(120, getHeight() / 5));
    promptPreviewEditor_.setBounds(promptPreviewArea);
    area.removeFromTop(8);

    auto importLabelRow = area.removeFromTop(22);
    importLabel_.setBounds(importLabelRow.removeFromLeft(56));
    previewLabel_.setBounds(importLabelRow);
    area.removeFromTop(4);

    auto lowerArea = area.removeFromTop(juce::jmax(160, getHeight() / 4));
    auto importBounds = lowerArea.removeFromLeft(lowerArea.getWidth() / 2);
    importEditor_.setBounds(importBounds.reduced(0, 0));
    previewEditor_.setBounds(lowerArea.reduced(4, 0));
    area.removeFromTop(8);

    auto bottomRow = area.removeFromTop(26);
    detectFormatButton_.setBounds(bottomRow.removeFromLeft(95).reduced(2, 0));
    validateImportButton_.setBounds(bottomRow.removeFromLeft(80).reduced(2, 0));
    applyImportButton_.setBounds(bottomRow.removeFromLeft(80).reduced(2, 0));
    overwriteExistingToggle_.setBounds(bottomRow.removeFromLeft(190));
    allowDestructiveToggle_.setBounds(bottomRow.removeFromLeft(170));
    statusLabel_.setBounds(bottomRow);
}

void WebCopilotPanelContent::onActivated() {
    refreshExportPreview();
}

void WebCopilotPanelContent::projectOpened([[maybe_unused]] const magda::ProjectInfo& info) {
    refreshExportPreview();
}

void WebCopilotPanelContent::projectSaved([[maybe_unused]] const magda::ProjectInfo& info) {
    refreshExportPreview();
}

void WebCopilotPanelContent::projectClosed() {
    refreshExportPreview();
}

void WebCopilotPanelContent::selectionTypeChanged([[maybe_unused]] magda::SelectionType newType) {
    if (shouldAutoRefreshFromSelection())
        refreshExportPreview();
}

void WebCopilotPanelContent::trackSelectionChanged([[maybe_unused]] magda::TrackId trackId) {
    if (shouldAutoRefreshFromSelection())
        refreshExportPreview();
}

void WebCopilotPanelContent::clipSelectionChanged([[maybe_unused]] magda::ClipId clipId) {
    if (shouldAutoRefreshFromSelection())
        refreshExportPreview();
}

void WebCopilotPanelContent::timeRangeSelectionChanged(
    [[maybe_unused]] const magda::TimeRangeSelection& selection) {
    if (shouldAutoRefreshFromSelection())
        refreshExportPreview();
}

magda::ExportScopeMode WebCopilotPanelContent::currentScopeMode() const {
    if (briefTypeBox_.getSelectedId() == 3)
        return magda::ExportScopeMode::CurrentSelection;

    auto scopeMode = comboIdToScopeMode(scopeBox_.getSelectedId());
    if (selectionOnlyToggle_.getToggleState() &&
        scopeMode == magda::ExportScopeMode::EntireProject) {
        scopeMode = magda::ExportScopeMode::CurrentSelection;
    }
    return scopeMode;
}

bool WebCopilotPanelContent::shouldAutoRefreshFromSelection() const {
    return currentScopeMode() != magda::ExportScopeMode::EntireProject;
}

juce::String WebCopilotPanelContent::buildCurrentBrief() const {
    magda::ExportOptions options;
    options.goalHint = goalEditor_.getText().trim();
    options.selectionOnly = currentScopeMode() != magda::ExportScopeMode::EntireProject;
    options.includeClipDetails = true;
    options.scopeMode = currentScopeMode();

    switch (briefTypeBox_.getSelectedId()) {
        case 2:
            return magda::ProjectBriefExporter::exportAnalysisBrief(options);
        case 3:
            return magda::ProjectBriefExporter::exportSelectionBrief(options);
        case 4:
            return magda::ProjectBriefExporter::exportFullProjectJson();
        case 1:
        default:
            return magda::ProjectBriefExporter::exportMusicBrief(options);
    }
}

juce::String WebCopilotPanelContent::buildCurrentPrompt(bool includeBrief) const {
    auto promptName = promptTypeBox_.getText();
    if (includeBrief)
        return magda::PromptTemplateGenerator::createPrompt(promptName, buildCurrentBrief());
    return magda::PromptTemplateGenerator::createPrompt(promptName);
}

void WebCopilotPanelContent::refreshExportPreview() {
    exportPreviewEditor_.setText(buildCurrentBrief(), false);
    refreshPromptPreview();
}

void WebCopilotPanelContent::refreshPromptPreview() {
    promptPreviewEditor_.setText(buildCurrentPrompt(true), false);
}

juce::String WebCopilotPanelContent::renderImportPreviewText(
    const magda::ImportPreview& preview) const {
    juce::StringArray lines;
    lines.add("Format: " + preview.formatName);
    lines.add("Valid: " + juce::String(preview.valid ? "yes" : "no"));
    lines.add("Destructive: " + juce::String(preview.destructive ? "yes" : "no"));

    if (!preview.targetTracks.isEmpty())
        lines.add("Target tracks: " + preview.targetTracks.joinIntoString(", "));

    if (preview.valid) {
        lines.add("Summary: "
                  + juce::String(preview.trackCreates) + " track create(s), "
                  + juce::String(preview.clipCreates) + " clip create(s), "
                  + juce::String(preview.noteAdds) + " note(s), "
                  + juce::String(preview.chordAdds) + " chord(s), "
                  + juce::String(preview.arpAdds) + " arp(s), "
                  + juce::String(preview.fxAdds) + " FX add(s)");
    }

    if (!preview.error.isEmpty()) {
        lines.add("");
        lines.add("Error:");
        lines.add(preview.error);
    }

    if (!preview.actions.isEmpty()) {
        lines.add("");
        lines.add("Planned actions:");
        for (const auto& action : preview.actions)
            lines.add("- " + action);
    }

    if (!preview.warnings.isEmpty()) {
        lines.add("");
        lines.add("Warnings:");
        for (const auto& warning : preview.warnings)
            lines.add("- " + warning);
    }

    return lines.joinIntoString("\n");
}

void WebCopilotPanelContent::validateImport() {
    lastPreview_ = importParser_.parse(importEditor_.getText());
    previewEditor_.setText(renderImportPreviewText(lastPreview_), false);
    applyImportButton_.setEnabled(lastPreview_.valid);

    if (lastPreview_.valid) {
        auto status = "Import parsed successfully as " + lastPreview_.formatName + ".";
        if (lastPreview_.warnings.isEmpty())
            setStatus(status, DarkTheme::getAccentColour());
        else
            setStatus(status + " Review warnings before applying.", juce::Colours::orange);
    } else {
        setStatus(lastPreview_.error.isNotEmpty() ? lastPreview_.error
                                                  : "Import validation failed.",
                  juce::Colours::salmon);
    }
}

void WebCopilotPanelContent::applyImport() {
    if (!lastPreview_.valid)
        validateImport();

    if (!lastPreview_.valid)
        return;

    if (lastPreview_.destructive && !allowDestructiveToggle_.getToggleState()) {
        setStatus("Import marked destructive. Enable 'Allow destructive apply' first.",
                  juce::Colours::orange);
        return;
    }

    juce::String results;
    magda::WebCopilotApplyOptions options;
    options.overwriteExistingClips = overwriteExistingToggle_.getToggleState();

    const bool ok = importParser_.apply(lastPreview_, results, options);

    juce::String combinedPreview = renderImportPreviewText(lastPreview_);
    if (results.isNotEmpty())
        combinedPreview << "\n\nApply results:\n" << results;
    previewEditor_.setText(combinedPreview, false);

    if (ok) {
        setStatus("Import applied successfully.", DarkTheme::getAccentColour());
        refreshExportPreview();
        validateImport();
    } else {
        setStatus(results.isNotEmpty() ? results : "Failed to apply import.",
                  juce::Colours::salmon);
    }
}

void WebCopilotPanelContent::detectImportFormat() {
    auto detected = magda::WebCopilotImportParser::detectFormatName(importEditor_.getText());
    if (detected.isEmpty() || detected == "UNKNOWN") {
        setStatus("Could not detect a supported import format.", juce::Colours::orange);
        return;
    }

    setStatus("Detected format: " + detected, DarkTheme::getAccentColour());
}

void WebCopilotPanelContent::saveCurrentExportToFile() {
    const auto extension = suggestedExtensionForBriefId(briefTypeBox_.getSelectedId());
    const auto wildcard = suggestedWildcardForBriefId(briefTypeBox_.getSelectedId());
    const auto baseName = briefTypeBox_.getText().toLowerCase().replaceCharacter(' ', '_');

    auto startDir = juce::File::getSpecialLocation(juce::File::userDocumentsDirectory)
                        .getChildFile("magda_" + baseName + extension);

    saveChooser_ = std::make_unique<juce::FileChooser>("Save Web Copilot export", startDir,
                                                       wildcard, true);

    auto flags = juce::FileBrowserComponent::saveMode |
                 juce::FileBrowserComponent::canSelectFiles |
                 juce::FileBrowserComponent::warnAboutOverwriting;

    saveChooser_->launchAsync(flags, [this, extension](const juce::FileChooser& chooser) {
        auto file = chooser.getResult();
        saveChooser_.reset();

        if (file == juce::File())
            return;

        if (!file.hasFileExtension(extension))
            file = file.withFileExtension(extension);

        auto text = buildCurrentBrief();
        const bool ok = file.replaceWithText(text);
        if (ok)
            setStatus("Export saved to " + file.getFileName(), DarkTheme::getAccentColour());
        else
            setStatus("Could not save export file.", juce::Colours::salmon);
    });
}

void WebCopilotPanelContent::setStatus(const juce::String& text, juce::Colour colour) {
    statusLabel_.setText(text, juce::dontSendNotification);
    statusLabel_.setColour(juce::Label::textColourId, colour);
}

}  // namespace magda::daw::ui
