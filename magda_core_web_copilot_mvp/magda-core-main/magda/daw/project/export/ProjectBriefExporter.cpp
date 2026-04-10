#include "ProjectBriefExporter.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <set>
#include <unordered_set>

#include "ProjectSummaryAnalyzer.hpp"
#include "../../core/ClipManager.hpp"
#include "../../core/SelectionManager.hpp"
#include "../../core/TrackManager.hpp"
#include "../ProjectManager.hpp"
#include "../serialization/ProjectSerializer.hpp"

namespace magda {
namespace {

struct ScopeContext {
    ProjectBriefScopeMode mode = ProjectBriefScopeMode::EntireProject;
    juce::String modeName = "project";
    juce::String selectedTrackName;
    juce::String selectedClipName;
    std::vector<TrackId> trackIds;
    std::unordered_set<ClipId> clipIds;
    double startBeats = 0.0;
    double endBeats = 0.0;
    bool hasBarRange = false;
};

juce::String modeName(ProjectBriefScopeMode mode) {
    switch (mode) {
        case ProjectBriefScopeMode::Auto:
            return "auto";
        case ProjectBriefScopeMode::EntireProject:
            return "project";
        case ProjectBriefScopeMode::SelectedTrack:
            return "track-selection";
        case ProjectBriefScopeMode::SelectedClip:
            return "clip-selection";
        case ProjectBriefScopeMode::TimeRange:
            return "time-range";
    }
    return "project";
}

juce::String clipTypeName(const ClipInfo& clip) {
    return juce::String(getClipTypeName(clip.type));
}

juce::Array<juce::var> toVarArray(const juce::StringArray& values) {
    juce::Array<juce::var> arr;
    for (const auto& value : values)
        arr.add(value);
    return arr;
}

const TrackInfo* findTrackById(const std::vector<TrackInfo>& tracks, TrackId trackId) {
    for (const auto& track : tracks) {
        if (track.id == trackId)
            return &track;
    }
    return nullptr;
}

const ClipInfo* findClipById(const std::vector<ClipInfo>& clips, ClipId clipId) {
    for (const auto& clip : clips) {
        if (clip.id == clipId)
            return &clip;
    }
    return nullptr;
}

ScopeContext resolveScope(const ProjectBriefExportOptions& options,
                          const std::vector<TrackInfo>& tracks,
                          const std::vector<ClipInfo>& clips,
                          const ProjectInfo& project) {
    ScopeContext scope;
    auto& selection = SelectionManager::getInstance();

    auto effectiveMode = options.scopeMode;
    if (effectiveMode == ProjectBriefScopeMode::Auto && options.preferSelectionContext) {
        if (selection.hasTimeRangeSelection())
            effectiveMode = ProjectBriefScopeMode::TimeRange;
        else if (selection.getSelectedClip() != INVALID_CLIP_ID || selection.getSelectedClipCount() > 0)
            effectiveMode = ProjectBriefScopeMode::SelectedClip;
        else if (selection.getSelectedTrack() != INVALID_TRACK_ID ||
                 selection.getSelectedTrackCount() > 0)
            effectiveMode = ProjectBriefScopeMode::SelectedTrack;
        else
            effectiveMode = ProjectBriefScopeMode::EntireProject;
    } else if (effectiveMode == ProjectBriefScopeMode::Auto) {
        effectiveMode = ProjectBriefScopeMode::EntireProject;
    }

    scope.mode = effectiveMode;
    scope.modeName = modeName(effectiveMode);

    switch (effectiveMode) {
        case ProjectBriefScopeMode::TimeRange: {
            const auto& timeRange = selection.getTimeRangeSelection();
            if (timeRange.isValid()) {
                scope.trackIds = timeRange.trackIds;
                scope.startBeats = (timeRange.startTime * project.tempo) / 60.0;
                scope.endBeats = (timeRange.endTime * project.tempo) / 60.0;
                scope.hasBarRange = true;
                break;
            }
            [[fallthrough]];
        }
        case ProjectBriefScopeMode::SelectedClip: {
            const auto selectedClip = selection.getSelectedClip();
            if (selectedClip != INVALID_CLIP_ID)
                scope.clipIds.insert(selectedClip);
            for (auto clipId : selection.getSelectedClips())
                scope.clipIds.insert(clipId);

            if (!scope.clipIds.empty()) {
                std::set<TrackId> uniqueTracks;
                double earliest = std::numeric_limits<double>::max();
                double latest = 0.0;
                for (auto clipId : scope.clipIds) {
                    if (const auto* clip = findClipById(clips, clipId)) {
                        uniqueTracks.insert(clip->trackId);
                        earliest = std::min(earliest, clip->getStartBeats(project.tempo));
                        latest = std::max(latest, clip->getEndBeats(project.tempo));
                        if (scope.selectedClipName.isEmpty())
                            scope.selectedClipName = clip->name;
                    }
                }
                scope.trackIds.assign(uniqueTracks.begin(), uniqueTracks.end());
                if (earliest != std::numeric_limits<double>::max()) {
                    scope.startBeats = earliest;
                    scope.endBeats = latest;
                    scope.hasBarRange = true;
                }
                if (scope.trackIds.size() == 1) {
                    if (const auto* track = findTrackById(tracks, scope.trackIds.front()))
                        scope.selectedTrackName = track->name;
                }
                break;
            }
            [[fallthrough]];
        }
        case ProjectBriefScopeMode::SelectedTrack: {
            std::set<TrackId> uniqueTracks;
            if (selection.getSelectedTrack() != INVALID_TRACK_ID)
                uniqueTracks.insert(selection.getSelectedTrack());
            for (auto trackId : selection.getSelectedTracks())
                uniqueTracks.insert(trackId);

            if (!uniqueTracks.empty()) {
                scope.trackIds.assign(uniqueTracks.begin(), uniqueTracks.end());
                if (scope.trackIds.size() == 1) {
                    if (const auto* track = findTrackById(tracks, scope.trackIds.front()))
                        scope.selectedTrackName = track->name;
                }
                break;
            }
            [[fallthrough]];
        }
        case ProjectBriefScopeMode::EntireProject:
        case ProjectBriefScopeMode::Auto: {
            for (const auto& track : tracks)
                scope.trackIds.push_back(track.id);
            break;
        }
    }

    if (scope.trackIds.empty()) {
        for (const auto& track : tracks)
            scope.trackIds.push_back(track.id);
        scope.mode = ProjectBriefScopeMode::EntireProject;
        scope.modeName = "project";
    }

    return scope;
}

juce::String defaultGoalHint(const juce::String& formatId, const ScopeContext& scope) {
    if (formatId == "MAGDA_ANALYSIS_BRIEF_V1") {
        if (scope.mode == ProjectBriefScopeMode::TimeRange || scope.mode == ProjectBriefScopeMode::SelectedClip)
            return "Analyze the selected passage for arrangement issues, missing support, and transition ideas.";
        return "Analyze arrangement density, section balance, and missing musical roles.";
    }

    if (scope.mode == ProjectBriefScopeMode::SelectedClip || scope.mode == ProjectBriefScopeMode::TimeRange)
        return "Generate continuation or variation that fits the selected scope without breaking the current groove.";
    if (scope.mode == ProjectBriefScopeMode::SelectedTrack)
        return "Generate material that supports the selected track while staying compatible with the rest of the project.";
    return "Generate complementary musical ideas that fit the current project context.";
}

}  // namespace

juce::String ProjectBriefExporter::exportBriefInternal(const juce::String& formatId,
                                                       const ProjectBriefExportOptions& options,
                                                       bool analysisMode) {
    auto project = ProjectManager::getInstance().getCurrentProjectInfo();
    if (project.name.trim().isEmpty())
        project.name = ProjectManager::getInstance().getProjectName();
    if (project.name.trim().isEmpty())
        project.name = "Untitled Project";

    auto& trackManager = TrackManager::getInstance();
    auto& clipManager = ClipManager::getInstance();

    const auto& tracks = trackManager.getTracks();
    auto allClips = clipManager.getClips();

    auto scope = resolveScope(options, tracks, allClips, project);

    auto* root = new juce::DynamicObject();
    root->setProperty("format", formatId);

    auto* projectObj = new juce::DynamicObject();
    projectObj->setProperty("name", project.name);
    projectObj->setProperty("tempo", project.tempo);
    juce::Array<juce::var> timeSig;
    timeSig.add(project.timeSignatureNumerator);
    timeSig.add(project.timeSignatureDenominator);
    projectObj->setProperty("time_signature", juce::var(timeSig));
    projectObj->setProperty("key", ProjectSummaryAnalyzer::describeKey(project));
    root->setProperty("project", juce::var(projectObj));

    auto* scopeObj = new juce::DynamicObject();
    scopeObj->setProperty("mode", scope.modeName);
    if (scope.selectedTrackName.isNotEmpty())
        scopeObj->setProperty("selected_track", scope.selectedTrackName);
    if (scope.selectedClipName.isNotEmpty())
        scopeObj->setProperty("selected_clip", scope.selectedClipName);
    if (scope.hasBarRange) {
        juce::Array<juce::var> bars;
        bars.add(ProjectSummaryAnalyzer::toBarNumber(scope.startBeats, project));
        bars.add(ProjectSummaryAnalyzer::toBarNumber(scope.endBeats, project));
        scopeObj->setProperty("bars", juce::var(bars));
    }
    root->setProperty("scope", juce::var(scopeObj));

    juce::Array<juce::var> tracksArray;
    int exportedTracks = 0;
    for (auto trackId : scope.trackIds) {
        const auto* track = findTrackById(tracks, trackId);
        if (track == nullptr)
            continue;

        std::vector<const ClipInfo*> relevantClips;
        for (const auto& clip : allClips) {
            if (clip.trackId != trackId)
                continue;
            if (scope.hasBarRange) {
                auto clipStart = clip.getStartBeats(project.tempo);
                auto clipEnd = clip.getEndBeats(project.tempo);
                if (clipEnd < scope.startBeats || clipStart > scope.endBeats)
                    continue;
            }
            if (!scope.clipIds.empty() && scope.mode == ProjectBriefScopeMode::SelectedClip &&
                scope.trackIds.size() == 1) {
                // Keep neighboring clips on the same track for context.
            }
            relevantClips.push_back(&clip);
        }

        auto* trackObj = new juce::DynamicObject();
        trackObj->setProperty("name", track->name);
        trackObj->setProperty("type", juce::String(getTrackTypeName(track->type)));
        trackObj->setProperty("role", ProjectSummaryAnalyzer::inferTrackRole(*track));
        trackObj->setProperty("summary",
                              ProjectSummaryAnalyzer::summariseTrack(*track, relevantClips, project));

        auto chords = ProjectSummaryAnalyzer::collectChordNames(relevantClips, 8);
        if (!chords.isEmpty())
            trackObj->setProperty("chords", juce::var(toVarArray(chords)));

        juce::Array<juce::var> clipSummaries;
        int clipBudget = analysisMode ? 4 : 2;
        for (int i = 0; i < static_cast<int>(relevantClips.size()) && i < clipBudget; ++i) {
            auto* clipObj = new juce::DynamicObject();
            const auto& clip = *relevantClips[static_cast<size_t>(i)];
            clipObj->setProperty("name", clip.name);
            clipObj->setProperty("kind", clipTypeName(clip));
            clipObj->setProperty("start_bar",
                                 ProjectSummaryAnalyzer::toBarNumber(clip.getStartBeats(project.tempo), project));
            clipObj->setProperty("length_bars",
                                 (clip.getEndBeats(project.tempo) - clip.getStartBeats(project.tempo)) /
                                     juce::jmax(1.0, ProjectSummaryAnalyzer::beatsPerBar(project)));
            clipObj->setProperty("summary",
                                 clip.type == ClipType::MIDI
                                     ? ProjectSummaryAnalyzer::describeMidiClip(clip, project)
                                     : ProjectSummaryAnalyzer::describeAudioClip(clip, project));
            clipSummaries.add(juce::var(clipObj));
        }
        if (clipSummaries.size() > 0)
            trackObj->setProperty("clips", juce::var(clipSummaries));

        tracksArray.add(juce::var(trackObj));
        exportedTracks++;
        if (exportedTracks >= options.maxTracks)
            break;
    }
    root->setProperty("tracks", juce::var(tracksArray));

    if (analysisMode) {
        auto windows = ProjectSummaryAnalyzer::estimateArrangementWindows(tracks, allClips, project, 8);
        juce::Array<juce::var> windowArray;
        for (const auto& window : windows) {
            auto* windowObj = new juce::DynamicObject();
            juce::Array<juce::var> bars;
            bars.add(window.startBar);
            bars.add(window.endBar);
            windowObj->setProperty("bars", juce::var(bars));
            windowObj->setProperty("density", window.density);
            windowObj->setProperty("active_tracks", juce::var(toVarArray(window.activeTrackNames)));
            windowObj->setProperty("active_roles", juce::var(toVarArray(window.activeRoles)));
            windowArray.add(juce::var(windowObj));
            if (windowArray.size() >= 12)
                break;
        }
        root->setProperty("arrangement_windows", juce::var(windowArray));

        auto gaps = ProjectSummaryAnalyzer::findPotentialGaps(windows, 6);
        if (!gaps.isEmpty())
            root->setProperty("potential_gaps", juce::var(toVarArray(gaps)));
    }

    auto goal = options.goalHint.trim();
    if (goal.isEmpty())
        goal = defaultGoalHint(formatId, scope);
    root->setProperty("goal", goal);

    return juce::JSON::toString(juce::var(root), true);
}

juce::String ProjectBriefExporter::exportMusicBrief(const ProjectBriefExportOptions& options) {
    return exportBriefInternal("MAGDA_MUSIC_BRIEF_V1", options, false);
}

juce::String ProjectBriefExporter::exportAnalysisBrief(const ProjectBriefExportOptions& options) {
    return exportBriefInternal("MAGDA_ANALYSIS_BRIEF_V1", options, true);
}

juce::String ProjectBriefExporter::exportSelectionBrief(const ProjectBriefExportOptions& options) {
    auto adjusted = options;
    adjusted.scopeMode = ProjectBriefScopeMode::Auto;
    adjusted.preferSelectionContext = true;
    return exportBriefInternal("MAGDA_SELECTION_BRIEF_V1", adjusted, false);
}

juce::String ProjectBriefExporter::exportFullProjectJson() {
    auto project = ProjectManager::getInstance().getCurrentProjectInfo();
    if (project.name.trim().isEmpty())
        project.name = ProjectManager::getInstance().getProjectName();
    return juce::JSON::toString(ProjectSerializer::serializeProject(project), true);
}

}  // namespace magda
