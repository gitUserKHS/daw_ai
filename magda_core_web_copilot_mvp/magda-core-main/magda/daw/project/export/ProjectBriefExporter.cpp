#include "ProjectBriefExporter.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <unordered_set>

#include "ProjectSummaryAnalyzer.hpp"
#include "../../core/ClipManager.hpp"
#include "../../core/SelectionManager.hpp"
#include "../../core/TrackManager.hpp"
#include "../ProjectManager.hpp"
#include "../serialization/ProjectSerializer.hpp"

namespace magda {
namespace {

constexpr double kBeatsPerBar = 4.0;

struct SelectionSnapshot {
    juce::String mode = "entire_project";
    juce::String requestedMode = "entire_project";
    juce::String appliedMode = "entire_project";
    juce::String warning;
    juce::StringArray selectedTrackNames;
    juce::StringArray selectedClipNames;
    std::unordered_set<TrackId> trackIds;
    std::unordered_set<ClipId> clipIds;
    bool hasBars = false;
    double startBar = 1.0;
    double endBar = 1.0;
    double startTime = 0.0;
    double endTime = 0.0;
};

juce::StringArray kNames = {"C",  "C#", "D",  "D#", "E",  "F",
                            "F#", "G",  "G#", "A",  "A#", "B"};

juce::String trimFloat(double value, int decimals = 2) {
    juce::String s(value, decimals);
    while (s.containsChar('.') && (s.endsWithChar('0') || s.endsWithChar('.'))) {
        if (s.endsWithChar('.')) {
            s = s.dropLastCharacters(1);
            break;
        }
        s = s.dropLastCharacters(1);
    }
    return s;
}

juce::var makeStringArrayVar(const juce::StringArray& strings) {
    juce::Array<juce::var> arr;
    for (const auto& value : strings)
        arr.add(value);
    return juce::var(arr);
}

juce::var makeNumberArrayVar(std::initializer_list<double> values) {
    juce::Array<juce::var> arr;
    for (double value : values)
        arr.add(value);
    return juce::var(arr);
}

juce::String keyToString(const ProjectInfo& info) {
    if (info.keyRoot < 0 || info.keyRoot >= kNames.size())
        return "Unknown";
    return kNames[info.keyRoot] + juce::String(info.keyQuality == 1 ? " minor" : " major");
}

const TrackInfo* findTrackById(const std::vector<TrackInfo>& tracks, TrackId trackId) {
    auto it = std::find_if(tracks.begin(), tracks.end(), [trackId](const TrackInfo& track) {
        return track.id == trackId;
    });
    return it != tracks.end() ? &(*it) : nullptr;
}

juce::String clipDisplayName(const ClipInfo& clip) {
    return clip.name.isNotEmpty() ? clip.name : (juce::String(getClipTypeName(clip.type)) + " Clip");
}

SelectionSnapshot captureSelection(double projectTempo, const std::vector<TrackInfo>& tracks,
                                   const std::vector<ClipInfo>& clips) {
    SelectionSnapshot snapshot;
    auto& selectionManager = SelectionManager::getInstance();

    auto addTrackName = [&snapshot, &tracks](TrackId trackId) {
        const auto* track = findTrackById(tracks, trackId);
        if (track && !snapshot.selectedTrackNames.contains(track->name))
            snapshot.selectedTrackNames.add(track->name);
    };

    auto addClipName = [&snapshot, &clips](ClipId clipId) {
        auto it = std::find_if(clips.begin(), clips.end(), [clipId](const ClipInfo& clip) {
            return clip.id == clipId;
        });
        if (it != clips.end()) {
            auto name = clipDisplayName(*it);
            if (!snapshot.selectedClipNames.contains(name))
                snapshot.selectedClipNames.add(name);
        }
    };

    if (selectionManager.hasTimeRangeSelection()) {
        const auto& range = selectionManager.getTimeRangeSelection();
        snapshot.mode = "time_range";
        snapshot.hasBars = true;
        snapshot.startTime = range.startTime;
        snapshot.endTime = range.endTime;
        const double startBeat = (range.startTime * projectTempo) / 60.0;
        const double endBeat = (range.endTime * projectTempo) / 60.0;
        snapshot.startBar = (startBeat / kBeatsPerBar) + 1.0;
        snapshot.endBar = juce::jmax(snapshot.startBar, endBeat / kBeatsPerBar);
        for (auto trackId : range.trackIds) {
            snapshot.trackIds.insert(trackId);
            addTrackName(trackId);
        }
        return snapshot;
    }

    const auto selectionType = selectionManager.getSelectionType();
    if (selectionType == SelectionType::Track || selectionType == SelectionType::MultiTrack) {
        snapshot.mode = selectionType == SelectionType::Track ? "selected_track" : "selected_tracks";
        for (auto trackId : selectionManager.getSelectedTracks()) {
            snapshot.trackIds.insert(trackId);
            addTrackName(trackId);
        }
        auto singleTrack = selectionManager.getSelectedTrack();
        if (singleTrack != INVALID_TRACK_ID) {
            snapshot.trackIds.insert(singleTrack);
            addTrackName(singleTrack);
        }
        return snapshot;
    }

    if (selectionType == SelectionType::Clip || selectionType == SelectionType::MultiClip) {
        snapshot.mode = selectionType == SelectionType::Clip ? "selected_clip" : "selected_clips";
        auto addClip = [&snapshot, &addTrackName, &addClipName, &clips](ClipId clipId) {
            snapshot.clipIds.insert(clipId);
            addClipName(clipId);
            auto it = std::find_if(clips.begin(), clips.end(), [clipId](const ClipInfo& clip) {
                return clip.id == clipId;
            });
            if (it != clips.end()) {
                snapshot.trackIds.insert(it->trackId);
                addTrackName(it->trackId);
            }
        };

        for (auto clipId : selectionManager.getSelectedClips())
            addClip(clipId);
        auto singleClip = selectionManager.getSelectedClip();
        if (singleClip != INVALID_CLIP_ID)
            addClip(singleClip);

        if (!snapshot.clipIds.empty()) {
            double minBeat = std::numeric_limits<double>::max();
            double maxBeat = 0.0;
            for (const auto& clip : clips) {
                if (snapshot.clipIds.count(clip.id) == 0)
                    continue;
                minBeat = std::min(minBeat, clip.getStartBeats(projectTempo));
                maxBeat = std::max(maxBeat, clip.getEndBeats(projectTempo));
            }
            if (minBeat != std::numeric_limits<double>::max()) {
                snapshot.hasBars = true;
                snapshot.startBar = (minBeat / kBeatsPerBar) + 1.0;
                snapshot.endBar = juce::jmax(snapshot.startBar, maxBeat / kBeatsPerBar);
                snapshot.startTime = (minBeat * 60.0) / projectTempo;
                snapshot.endTime = (maxBeat * 60.0) / projectTempo;
            }
        }
        return snapshot;
    }

    return snapshot;
}

juce::String scopeModeToString(ExportScopeMode scopeMode) {
    switch (scopeMode) {
        case ExportScopeMode::EntireProject:
            return "entire_project";
        case ExportScopeMode::CurrentSelection:
            return "current_selection";
        case ExportScopeMode::SelectedTracks:
            return "selected_tracks";
        case ExportScopeMode::SelectedClips:
            return "selected_clips";
        case ExportScopeMode::SelectedBars:
            return "selected_bars";
    }
    return "entire_project";
}

void fillTrackNames(SelectionSnapshot& snapshot, const std::vector<TrackInfo>& tracks) {
    snapshot.selectedTrackNames.clear();
    for (auto trackId : snapshot.trackIds) {
        if (const auto* track = findTrackById(tracks, trackId)) {
            if (!snapshot.selectedTrackNames.contains(track->name))
                snapshot.selectedTrackNames.add(track->name);
        }
    }
}

void fillClipNames(SelectionSnapshot& snapshot, const std::vector<ClipInfo>& clips) {
    snapshot.selectedClipNames.clear();
    for (auto clipId : snapshot.clipIds) {
        auto it = std::find_if(clips.begin(), clips.end(), [clipId](const ClipInfo& clip) {
            return clip.id == clipId;
        });
        if (it != clips.end()) {
            auto name = clipDisplayName(*it);
            if (!snapshot.selectedClipNames.contains(name))
                snapshot.selectedClipNames.add(name);
        }
    }
}

void deriveBarBoundsFromClips(SelectionSnapshot& snapshot, const std::vector<ClipInfo>& clips,
                              double projectTempo) {
    if (snapshot.clipIds.empty())
        return;

    double minBeat = std::numeric_limits<double>::max();
    double maxBeat = 0.0;
    for (const auto& clip : clips) {
        if (snapshot.clipIds.count(clip.id) == 0)
            continue;
        minBeat = std::min(minBeat, clip.getStartBeats(projectTempo));
        maxBeat = std::max(maxBeat, clip.getEndBeats(projectTempo));
        snapshot.trackIds.insert(clip.trackId);
    }

    if (minBeat == std::numeric_limits<double>::max())
        return;

    snapshot.hasBars = true;
    snapshot.startBar = (minBeat / kBeatsPerBar) + 1.0;
    snapshot.endBar = juce::jmax(snapshot.startBar, maxBeat / kBeatsPerBar);
    snapshot.startTime = (minBeat * 60.0) / projectTempo;
    snapshot.endTime = (maxBeat * 60.0) / projectTempo;
}

SelectionSnapshot deriveSelectionForScope(const SelectionSnapshot& actual,
                                          ExportScopeMode requestedScope,
                                          const std::vector<TrackInfo>& tracks,
                                          const std::vector<ClipInfo>& clips,
                                          double projectTempo) {
    SelectionSnapshot derived;
    derived.requestedMode = scopeModeToString(requestedScope);

    if (requestedScope == ExportScopeMode::EntireProject) {
        derived.mode = "entire_project";
        derived.appliedMode = derived.mode;
        return derived;
    }

    if (requestedScope == ExportScopeMode::CurrentSelection) {
        derived = actual;
        derived.requestedMode = scopeModeToString(requestedScope);
        derived.appliedMode = actual.mode;
        return derived;
    }

    if (requestedScope == ExportScopeMode::SelectedTracks) {
        derived.mode = "selected_tracks";
        derived.appliedMode = derived.mode;
        derived.trackIds = actual.trackIds;
        fillTrackNames(derived, tracks);
        if (derived.trackIds.empty()) {
            derived.warning = "No selected track context was available. Falling back to entire project.";
            derived.mode = "entire_project";
            derived.appliedMode = derived.mode;
        }
        return derived;
    }

    if (requestedScope == ExportScopeMode::SelectedClips) {
        derived.mode = "selected_clips";
        derived.appliedMode = derived.mode;
        derived.clipIds = actual.clipIds;
        derived.trackIds = actual.trackIds;

        if (derived.clipIds.empty()) {
            for (const auto& clip : clips) {
                const bool trackMatches = actual.trackIds.empty() || actual.trackIds.count(clip.trackId) > 0;
                const bool barMatches = !actual.hasBars || clip.overlaps(actual.startTime, actual.endTime);
                if (trackMatches && barMatches)
                    derived.clipIds.insert(clip.id);
            }
            if (!derived.clipIds.empty()) {
                derived.appliedMode = actual.hasBars ? "selected_clips_from_bars" : "selected_clips_from_tracks";
            }
        }

        fillClipNames(derived, clips);
        deriveBarBoundsFromClips(derived, clips, projectTempo);
        fillTrackNames(derived, tracks);
        if (derived.clipIds.empty()) {
            derived.warning = "No clips were available for the requested clip scope. Falling back to current selection.";
            derived = actual;
            derived.requestedMode = scopeModeToString(requestedScope);
            derived.appliedMode = actual.mode;
        }
        return derived;
    }

    if (requestedScope == ExportScopeMode::SelectedBars) {
        derived.mode = "selected_bars";
        derived.appliedMode = derived.mode;

        if (actual.hasBars) {
            derived.hasBars = true;
            derived.startBar = actual.startBar;
            derived.endBar = actual.endBar;
            derived.startTime = actual.startTime;
            derived.endTime = actual.endTime;
            derived.trackIds = actual.trackIds;
            fillTrackNames(derived, tracks);
            return derived;
        }

        derived.clipIds = actual.clipIds;
        deriveBarBoundsFromClips(derived, clips, projectTempo);
        fillClipNames(derived, clips);
        fillTrackNames(derived, tracks);
        if (derived.hasBars) {
            derived.appliedMode = "selected_bars_from_clips";
            return derived;
        }

        derived.warning = "No bar range was selected. Falling back to current selection.";
        derived = actual;
        derived.requestedMode = scopeModeToString(requestedScope);
        derived.appliedMode = actual.mode;
        return derived;
    }

    return actual;
}

std::vector<TrackInfo> filterTracks(const std::vector<TrackInfo>& allTracks,
                                    const SelectionSnapshot& selection, bool selectionOnly) {
    if (!selectionOnly || (selection.trackIds.empty() && selection.clipIds.empty() && !selection.hasBars))
        return allTracks;

    std::vector<TrackInfo> filtered;
    for (const auto& track : allTracks) {
        if (selection.trackIds.count(track.id) > 0)
            filtered.push_back(track);
    }
    return filtered.empty() ? allTracks : filtered;
}

std::vector<ClipInfo> filterClipsForTrack(const std::vector<ClipInfo>& allClips, TrackId trackId,
                                          const SelectionSnapshot& selection,
                                          bool selectionOnly) {
    std::vector<ClipInfo> filtered;
    for (const auto& clip : allClips) {
        if (clip.trackId != trackId)
            continue;

        if (!selectionOnly) {
            filtered.push_back(clip);
            continue;
        }

        if (!selection.clipIds.empty()) {
            if (selection.clipIds.count(clip.id) > 0)
                filtered.push_back(clip);
            continue;
        }

        if (selection.hasBars &&
            (selection.mode == "time_range" || selection.mode == "selected_bars" ||
             selection.mode == "selected_bars_from_clips")) {
            if (clip.overlaps(selection.startTime, selection.endTime))
                filtered.push_back(clip);
            continue;
        }

        if (!selection.trackIds.empty() && selection.trackIds.count(trackId) > 0)
            filtered.push_back(clip);
    }
    return filtered;
}

juce::var buildProjectObject(const ProjectInfo& info) {
    auto* projectObj = new juce::DynamicObject();
    projectObj->setProperty("name", info.name);
    projectObj->setProperty("tempo", info.tempo);
    projectObj->setProperty(
        "time_signature",
        makeNumberArrayVar({static_cast<double>(info.timeSignatureNumerator),
                            static_cast<double>(info.timeSignatureDenominator)}));
    projectObj->setProperty("key", keyToString(info));
    projectObj->setProperty("loop_enabled", info.loopEnabled);
    return juce::var(projectObj);
}

juce::var buildScopeObject(const SelectionSnapshot& selection) {
    auto* scopeObj = new juce::DynamicObject();
    scopeObj->setProperty("mode", selection.mode);
    scopeObj->setProperty("requested_mode", selection.requestedMode);
    scopeObj->setProperty("applied_mode", selection.appliedMode);
    if (!selection.selectedTrackNames.isEmpty())
        scopeObj->setProperty("selected_tracks", makeStringArrayVar(selection.selectedTrackNames));
    if (!selection.selectedClipNames.isEmpty())
        scopeObj->setProperty("selected_clips", makeStringArrayVar(selection.selectedClipNames));
    if (selection.hasBars)
        scopeObj->setProperty("bars", makeNumberArrayVar({selection.startBar, selection.endBar}));
    if (selection.warning.isNotEmpty())
        scopeObj->setProperty("warning", selection.warning);
    return juce::var(scopeObj);
}

juce::var buildTrackObject(const TrackSummary& summary) {
    auto* trackObj = new juce::DynamicObject();
    trackObj->setProperty("name", summary.name);
    trackObj->setProperty("role", summary.role);
    trackObj->setProperty("type", summary.type);
    trackObj->setProperty("selected", summary.selected);
    trackObj->setProperty("summary", summary.summary);
    trackObj->setProperty("clip_count", summary.clipCount);
    trackObj->setProperty("midi_clip_count", summary.midiClipCount);
    trackObj->setProperty("audio_clip_count", summary.audioClipCount);
    trackObj->setProperty("note_count", summary.noteCount);
    if (!summary.chords.isEmpty())
        trackObj->setProperty("chords", makeStringArrayVar(summary.chords));

    juce::Array<juce::var> clipArray;
    for (const auto& clip : summary.clips) {
        auto* clipObj = new juce::DynamicObject();
        clipObj->setProperty("name", clip.name);
        clipObj->setProperty("kind", clip.kind);
        clipObj->setProperty("view", clip.view);
        clipObj->setProperty("start_bar", clip.startBar);
        clipObj->setProperty("length_bars", clip.lengthBars);
        clipObj->setProperty("note_count", clip.noteCount);
        clipObj->setProperty("chord_count", clip.chordCount);
        clipObj->setProperty("summary", clip.summary);
        if (!clip.chords.isEmpty())
            clipObj->setProperty("chords", makeStringArrayVar(clip.chords));
        clipArray.add(juce::var(clipObj));
    }
    if (!clipArray.isEmpty())
        trackObj->setProperty("clips", juce::var(clipArray));

    return juce::var(trackObj);
}

void fillTracksArray(juce::DynamicObject& root, const ExportOptions& options, bool selectionOnly,
                     double& outTotalBars) {
    const auto& projectManager = ProjectManager::getInstance();
    const auto& projectInfo = projectManager.getCurrentProjectInfo();
    const auto& trackManager = TrackManager::getInstance();
    const auto& clipManager = ClipManager::getInstance();

    auto allTracks = trackManager.getTracks();
    auto allClips = clipManager.getClips();
    auto rawSelection = captureSelection(projectInfo.tempo, allTracks, allClips);
    auto scopeMode = options.scopeMode;
    if (options.selectionOnly && scopeMode == ExportScopeMode::EntireProject)
        scopeMode = ExportScopeMode::CurrentSelection;
    auto selection = deriveSelectionForScope(rawSelection, scopeMode, allTracks, allClips,
                                             projectInfo.tempo);
    const bool shouldFilter = scopeMode != ExportScopeMode::EntireProject;
    auto filteredTracks = filterTracks(allTracks, selection, shouldFilter);

    root.setProperty("project", buildProjectObject(projectInfo));
    root.setProperty("scope", buildScopeObject(selection));

    juce::Array<juce::var> trackArray;
    std::vector<TrackSummary> summaries;

    for (const auto& track : filteredTracks) {
        auto trackClips = filterClipsForTrack(allClips, track.id, selection, shouldFilter);
        auto summary = ProjectSummaryAnalyzer::summarizeTrack(track, trackClips, projectInfo.tempo,
                                                              options.includeClipDetails);
        summary.selected = selection.trackIds.count(track.id) > 0;
        trackArray.add(buildTrackObject(summary));
        summaries.push_back(summary);

        for (const auto& clip : trackClips) {
            if (clip.view != ClipView::Arrangement)
                continue;
            outTotalBars = std::max(outTotalBars, clip.getEndBeats(projectInfo.tempo) / kBeatsPerBar);
        }
    }

    root.setProperty("tracks", juce::var(trackArray));
    root.setProperty("track_count", static_cast<int>(filteredTracks.size()));
    root.setProperty("arrangement_summary",
                     ProjectSummaryAnalyzer::summarizeArrangement(summaries, outTotalBars));
    root.setProperty("potential_issues",
                     makeStringArrayVar(ProjectSummaryAnalyzer::suggestIssues(summaries, outTotalBars)));
}

}  // namespace

juce::var ProjectBriefExporter::buildMusicBriefVar(const ExportOptions& options, bool selectionOnly,
                                                   const juce::String& formatName) {
    auto* rootObj = new juce::DynamicObject();
    rootObj->setProperty("format", formatName);

    double totalBars = 0.0;
    fillTracksArray(*rootObj, options, selectionOnly, totalBars);
    rootObj->setProperty("estimated_total_bars", totalBars);
    rootObj->setProperty(
        "goal",
        options.goalHint.isNotEmpty()
            ? options.goalHint
            : juce::String("Generate musical ideas that fit the current project context."));

    return juce::var(rootObj);
}

juce::var ProjectBriefExporter::buildAnalysisBriefVar(const ExportOptions& options,
                                                      bool selectionOnly,
                                                      const juce::String& formatName) {
    auto* rootObj = new juce::DynamicObject();
    rootObj->setProperty("format", formatName);

    double totalBars = 0.0;
    fillTracksArray(*rootObj, options, selectionOnly, totalBars);
    rootObj->setProperty("estimated_total_bars", totalBars);
    rootObj->setProperty(
        "analysis_focus",
        options.goalHint.isNotEmpty() ? options.goalHint
                                      : juce::String("Analyze arrangement, density, balance, and missing parts."));

    return juce::var(rootObj);
}

juce::String ProjectBriefExporter::exportMusicBrief(const ExportOptions& options) {
    return juce::JSON::toString(buildMusicBriefVar(options, options.selectionOnly,
                                                   "MAGDA_MUSIC_BRIEF_V1"),
                                true);
}

juce::String ProjectBriefExporter::exportAnalysisBrief(const ExportOptions& options) {
    return juce::JSON::toString(buildAnalysisBriefVar(options, options.selectionOnly,
                                                      "MAGDA_ANALYSIS_BRIEF_V1"),
                                true);
}

juce::String ProjectBriefExporter::exportSelectionBrief(const ExportOptions& options) {
    ExportOptions effective = options;
    effective.selectionOnly = true;
    if (effective.scopeMode == ExportScopeMode::EntireProject)
        effective.scopeMode = ExportScopeMode::CurrentSelection;
    return juce::JSON::toString(buildMusicBriefVar(effective, true, "MAGDA_SELECTION_BRIEF_V1"),
                                true);
}

juce::String ProjectBriefExporter::exportFullProjectJson() {
    const auto& projectInfo = ProjectManager::getInstance().getCurrentProjectInfo();
    auto serialized = ProjectSerializer::serializeProject(projectInfo);
    if (auto* root = serialized.getDynamicObject())
        root->setProperty("format", "MAGDA_PROJECT_JSON_V1");
    return juce::JSON::toString(serialized, true);
}

}  // namespace magda
