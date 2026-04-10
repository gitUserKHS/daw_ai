#include "DrumPatternWebBridge.hpp"

#include <algorithm>
#include <cmath>
#include <map>

namespace magda {
namespace {

constexpr double kDefaultStepResolution = 0.25;

juce::var makeStringArrayVar(const juce::StringArray& values) {
    juce::Array<juce::var> array;
    for (const auto& value : values)
        array.add(value);
    return juce::var(array);
}

juce::String trimFloat(double value, int decimals = 2) {
    juce::String text(value, decimals);
    while (text.containsChar('.') && (text.endsWithChar('0') || text.endsWithChar('.'))) {
        if (text.endsWithChar('.')) {
            text = text.dropLastCharacters(1);
            break;
        }
        text = text.dropLastCharacters(1);
    }
    return text;
}

juce::String noteNameStandardImpl(int midiNote) {
    static constexpr const char* kNames[] = {"C",  "C#", "D",  "D#", "E",  "F",
                                             "F#", "G",  "G#", "A",  "A#", "B"};
    midiNote = juce::jlimit(0, 127, midiNote);
    const int octave = (midiNote / 12) - 1;
    return juce::String(kNames[midiNote % 12]) + juce::String(octave);
}

juce::String normalizeName(const juce::String& value) {
    return value.trim().toLowerCase().retainCharacters("abcdefghijklmnopqrstuvwxyz0123456789#");
}

juce::String normalizeInput(const juce::String& input) {
    juce::StringArray lines;
    lines.addLines(input);

    juce::StringArray cleaned;
    for (const auto& rawLine : lines) {
        auto trimmed = rawLine.trim();
        if (trimmed.startsWith("```"))
            continue;
        cleaned.add(rawLine.trimEnd());
    }
    return cleaned.joinIntoString("\n").trim();
}

juce::String extractBalancedJsonObject(const juce::String& text, int startIndex, int& outEndIndex) {
    bool inString = false;
    bool escaped = false;
    int depth = 0;
    for (int i = startIndex; i < text.length(); ++i) {
        auto ch = text[i];
        if (escaped) {
            escaped = false;
            continue;
        }
        if (ch == '\\') {
            escaped = true;
            continue;
        }
        if (ch == '"') {
            inString = !inString;
            continue;
        }
        if (inString)
            continue;

        if (ch == '{')
            ++depth;
        else if (ch == '}') {
            --depth;
            if (depth == 0) {
                outEndIndex = i;
                return text.substring(startIndex, i + 1);
            }
        }
    }

    outEndIndex = -1;
    return {};
}

std::vector<juce::String> extractJsonCandidates(const juce::String& text) {
    std::vector<juce::String> candidates;
    for (int i = 0; i < text.length(); ++i) {
        if (text[i] != '{')
            continue;
        int endIndex = -1;
        auto candidate = extractBalancedJsonObject(text, i, endIndex);
        if (candidate.isEmpty())
            continue;
        candidates.push_back(candidate.trim());
        if (endIndex > i)
            i = endIndex;
    }
    return candidates;
}

const juce::DynamicObject* asObject(const juce::var& value) {
    return value.getDynamicObject();
}

juce::String getString(const juce::var& value, const juce::String& fallback = {}) {
    if (value.isVoid() || value.isUndefined() || value.isArray())
        return fallback;
    auto text = value.toString().trim();
    return text.isNotEmpty() ? text : fallback;
}

double getDouble(const juce::var& value, double fallback = 0.0) {
    if (value.isVoid() || value.isUndefined())
        return fallback;
    return static_cast<double>(value);
}

int getInt(const juce::var& value, int fallback = 0) {
    if (value.isVoid() || value.isUndefined())
        return fallback;
    return static_cast<int>(value);
}

juce::var buildHitVar(double beat, double stepResolution, int velocity) {
    auto* obj = new juce::DynamicObject();
    obj->setProperty("step", static_cast<int>(std::round(beat / stepResolution)));
    obj->setProperty("beat", beat);
    obj->setProperty("velocity", velocity);
    return juce::var(obj);
}

juce::var buildPadVar(const DrumPadDescriptor& pad,
                      const std::vector<MidiNote>& hits,
                      double stepResolution) {
    auto* obj = new juce::DynamicObject();
    obj->setProperty("name", pad.name);
    obj->setProperty("note", pad.noteNumber);
    obj->setProperty("note_name", noteNameStandardImpl(pad.noteNumber));

    juce::Array<juce::var> steps;
    for (const auto& hit : hits)
        steps.add(buildHitVar(hit.startBeat, stepResolution, hit.velocity));
    obj->setProperty("hits", juce::var(steps));
    return juce::var(obj);
}

juce::String buildTaskPrompt(const juce::String& lowerTemplate, const juce::String& goalHint) {
    juce::String prompt;
    if (lowerTemplate.contains("fill")) {
        prompt = "Write a short transition or fill variation that increases energy without destroying the groove. Keep the kick and snare anchors understandable.";
    } else if (lowerTemplate.contains("hat")) {
        prompt = "Keep the core beat but make the hi-hat layer more interesting with tasteful syncopation and accent variation.";
    } else if (lowerTemplate.contains("sparse")) {
        prompt = "Make the beat sparser and groovier. Remove unnecessary hits and lean into a stronger pocket.";
    } else if (lowerTemplate.contains("variation")) {
        prompt = "Create a variation of the current drum pattern that still feels like the same beat family.";
    } else if (lowerTemplate.contains("user")) {
        prompt = "Follow the user's goal closely while staying compatible with the current drum-grid kit.";
    } else {
        prompt = "Create a fresh FL-style drum pattern for the current drum-grid kit. Focus on a usable groove, clear downbeats, and believable pad usage.";
    }

    if (goalHint.isNotEmpty())
        prompt << "\n\nUser goal: " << goalHint.trim();

    return prompt;
}

int resolvePadNote(const juce::var& value, const std::map<juce::String, int>& nameToNote, int fallback) {
    if (value.isInt() || value.isInt64() || value.isDouble())
        return juce::jlimit(0, 127, static_cast<int>(value));

    auto text = value.toString().trim();
    if (text.isEmpty())
        return fallback;

    if (text.containsOnly("0123456789"))
        return juce::jlimit(0, 127, text.getIntValue());

    auto normalized = normalizeName(text);
    auto it = nameToNote.find(normalized);
    if (it != nameToNote.end())
        return it->second;

    return fallback;
}

bool parsePadsArray(const juce::var& root,
                    const std::vector<DrumPadDescriptor>& availablePads,
                    juce::String& outDescription,
                    std::vector<MidiNote>& outNotes,
                    bool& outReplaceExisting,
                    juce::StringArray& outWarnings,
                    juce::String& outError) {
    outDescription.clear();
    outNotes.clear();
    outWarnings.clear();
    outError.clear();
    outReplaceExisting = true;

    const juce::Array<juce::var>* padsArray = nullptr;
    juce::String formatName;
    double stepResolution = kDefaultStepResolution;

    auto inspectObject = [&](const juce::DynamicObject* obj) {
        if (!obj)
            return;
        if (formatName.isEmpty())
            formatName = getString(obj->getProperty("format"));
        if (outDescription.isEmpty())
            outDescription = getString(obj->getProperty("description"),
                                       getString(obj->getProperty("label"), getString(obj->getProperty("name"))));
        const auto mode = getString(obj->getProperty("mode"), "replace").toLowerCase();
        if (mode == "append")
            outReplaceExisting = false;
        if (obj->hasProperty("step_resolution"))
            stepResolution = getDouble(obj->getProperty("step_resolution"), stepResolution);
        if (!padsArray) {
            for (auto key : {"pads", "rows", "tracks"}) {
                if (obj->hasProperty(key) && obj->getProperty(key).isArray()) {
                    padsArray = obj->getProperty(key).getArray();
                    break;
                }
            }
        }
    };

    if (const auto* obj = asObject(root)) {
        inspectObject(obj);
        for (auto nestedName : {"pattern", "result"}) {
            if (const auto* nested = asObject(obj->getProperty(nestedName)))
                inspectObject(nested);
        }
    }

    if (padsArray == nullptr) {
        outError = "Drum pattern JSON must contain a pads array.";
        return false;
    }

    if (formatName.isNotEmpty() && !formatName.equalsIgnoreCase("MAGDA_DRUM_PATTERN_V1"))
        outWarnings.add("Unexpected format '" + formatName + "'. Parsed as a drum pattern anyway.");
    if (formatName.isEmpty())
        outWarnings.add("Response omitted format. Parsed as a drum pattern because a valid pads array was found.");

    std::map<juce::String, int> nameToNote;
    for (const auto& pad : availablePads) {
        nameToNote[normalizeName(pad.name)] = pad.noteNumber;
        nameToNote[normalizeName(noteNameStandardImpl(pad.noteNumber))] = pad.noteNumber;
    }

    for (const auto& padValue : *padsArray) {
        const auto* padObj = asObject(padValue);
        if (!padObj) {
            outError = "Each pad entry must be a JSON object.";
            return false;
        }

        const int noteNumber = resolvePadNote(padObj->getProperty("note"), nameToNote,
                                              resolvePadNote(padObj->getProperty("name"), nameToNote,
                                                             daw::audio::DrumGridPlugin::baseNote));
        const int defaultVelocity = juce::jlimit(1, 127, getInt(padObj->getProperty("velocity"), 100));
        const double defaultLengthBeats = getDouble(padObj->getProperty("length_beats"),
                                                    getDouble(padObj->getProperty("length"), stepResolution));

        const juce::Array<juce::var>* hitsArray = nullptr;
        for (auto key : {"hits", "steps", "events"}) {
            if (padObj->hasProperty(key) && padObj->getProperty(key).isArray()) {
                hitsArray = padObj->getProperty(key).getArray();
                break;
            }
        }

        if (!hitsArray)
            continue;

        for (const auto& hitValue : *hitsArray) {
            MidiNote note;
            note.noteNumber = noteNumber;
            note.velocity = defaultVelocity;
            note.lengthBeats = defaultLengthBeats;

            if (hitValue.isInt() || hitValue.isInt64()) {
                note.startBeat = static_cast<int>(hitValue) * stepResolution;
            } else if (hitValue.isDouble()) {
                const double raw = static_cast<double>(hitValue);
                note.startBeat = std::floor(raw) == raw ? raw * stepResolution : raw;
            } else if (const auto* hitObj = asObject(hitValue)) {
                if (hitObj->hasProperty("beat"))
                    note.startBeat = getDouble(hitObj->getProperty("beat"), 0.0);
                else
                    note.startBeat = getDouble(hitObj->getProperty("step"), 0.0) * stepResolution;
                note.velocity = juce::jlimit(1, 127, getInt(hitObj->getProperty("velocity"), defaultVelocity));
                note.lengthBeats = getDouble(hitObj->getProperty("length_beats"),
                                             getDouble(hitObj->getProperty("length"), defaultLengthBeats));
                if (hitObj->hasProperty("length_steps"))
                    note.lengthBeats = getDouble(hitObj->getProperty("length_steps"), 1.0) * stepResolution;
            } else {
                continue;
            }

            outNotes.push_back(note);
        }
    }

    if (outDescription.isEmpty())
        outDescription = "Imported drum pattern";
    return true;
}

}  // namespace

juce::StringArray DrumPatternWebBridge::getPromptTemplateNames() {
    return {"New Beat", "Variation", "Sparse Groove", "Transition Fill",
            "Interesting Hats", "Follow User Prompt"};
}

juce::String DrumPatternWebBridge::noteNameStandard(int midiNote) {
    return noteNameStandardImpl(midiNote);
}

std::vector<DrumPadDescriptor> DrumPatternWebBridge::buildPadDescriptors(
    const daw::audio::DrumGridPlugin* plugin) {
    std::vector<DrumPadDescriptor> pads;
    if (!plugin)
        return pads;

    for (const auto& chainPtr : plugin->getChains()) {
        if (!chainPtr)
            continue;
        DrumPadDescriptor pad;
        pad.noteNumber = chainPtr->lowNote;
        pad.name = chainPtr->name.isNotEmpty() ? chainPtr->name : noteNameStandardImpl(chainPtr->lowNote);
        pads.push_back(pad);
    }

    std::sort(pads.begin(), pads.end(), [](const DrumPadDescriptor& a, const DrumPadDescriptor& b) {
        return a.noteNumber < b.noteNumber;
    });
    return pads;
}

juce::String DrumPatternWebBridge::exportPatternBrief(const ClipInfo& clip,
                                                      const daw::audio::DrumGridPlugin* plugin,
                                                      const juce::String& goalHint) {
    auto padDescriptors = buildPadDescriptors(plugin);
    if (padDescriptors.empty()) {
        for (int i = 0; i < 16; ++i) {
            padDescriptors.push_back({daw::audio::DrumGridPlugin::baseNote + i,
                                      noteNameStandardImpl(daw::audio::DrumGridPlugin::baseNote + i)});
        }
    }

    std::map<int, std::vector<MidiNote>> hitsByNote;
    for (const auto& note : clip.midiNotes)
        hitsByNote[note.noteNumber].push_back(note);

    juce::Array<juce::var> padsArray;
    juce::StringArray activeNames;
    for (const auto& pad : padDescriptors) {
        auto it = hitsByNote.find(pad.noteNumber);
        std::vector<MidiNote> hits;
        if (it != hitsByNote.end())
            hits = it->second;
        if (!hits.empty())
            activeNames.add(pad.name);
        padsArray.add(buildPadVar(pad, hits, kDefaultStepResolution));
    }

    auto* root = new juce::DynamicObject();
    root->setProperty("format", "MAGDA_DRUM_PATTERN_BRIEF_V1");

    auto* clipObj = new juce::DynamicObject();
    clipObj->setProperty("clip_id", clip.id);
    clipObj->setProperty("track_id", clip.trackId);
    clipObj->setProperty("name", clip.name.isNotEmpty() ? clip.name : juce::String("Drum Clip"));
    clipObj->setProperty("length_beats", clip.lengthBeats > 0.0 ? clip.lengthBeats : 16.0);
    clipObj->setProperty("step_resolution", kDefaultStepResolution);
    clipObj->setProperty("note_count", static_cast<int>(clip.midiNotes.size()));
    clipObj->setProperty("active_pads", makeStringArrayVar(activeNames));
    root->setProperty("clip", juce::var(clipObj));

    root->setProperty("pads", juce::var(padsArray));
    root->setProperty(
        "goal",
        goalHint.isNotEmpty() ? goalHint
                              : juce::String("Generate a useful FL-style drum pattern that fits this kit."));

    return juce::JSON::toString(juce::var(root), true);
}

juce::String DrumPatternWebBridge::createPrompt(const juce::String& templateName,
                                                const ClipInfo& clip,
                                                const daw::audio::DrumGridPlugin* plugin,
                                                const juce::String& goalHint) {
    juce::String prompt = "You are collaborating on a MAGDA drum-grid pattern.\n\n";
    prompt << buildTaskPrompt(templateName.toLowerCase(), goalHint) << "\n\n";
    prompt << R"PROMPT(Output requirements:
- Return only valid JSON (no markdown fences, no prose, no explanations)
- Use format: MAGDA_DRUM_PATTERN_V1
- Include a short description field
- Include a mode field set to either "replace" or "append"
- Include a step_resolution field in beats (default 0.25)
- Include a pads array

JSON shape:
{
  "format": "MAGDA_DRUM_PATTERN_V1",
  "description": "short label",
  "mode": "replace",
  "step_resolution": 0.25,
  "pads": [
    {"name": "Kick", "note": 36, "hits": [0, 4, 8, 12], "velocity": 110, "length_beats": 0.25}
  ]
}

Guidance:
- Use only pads that exist in the brief unless there is a musical reason not to
- Keep the kick/snare anchors readable
- Use hats and percussion for motion, not chaos
- Variation is good; randomness is not
)PROMPT";
    prompt << "\nCurrent drum brief:\n" << exportPatternBrief(clip, plugin, goalHint).trim() << "\n";
    return prompt.trim();
}

DrumPatternImportResult DrumPatternWebBridge::parsePatternResponse(
    const juce::String& input,
    const std::vector<DrumPadDescriptor>& availablePads) {
    DrumPatternImportResult result;
    result.normalizedPayload = normalizeInput(input);
    if (result.normalizedPayload.isEmpty()) {
        result.error = "No drum pattern text was provided.";
        return result;
    }

    auto candidates = extractJsonCandidates(result.normalizedPayload);
    const auto trimmedPayload = result.normalizedPayload.trim();
    if (candidates.empty() && trimmedPayload.startsWithChar('{'))
        candidates.push_back(trimmedPayload);

    for (auto it = candidates.rbegin(); it != candidates.rend(); ++it) {
        auto json = juce::JSON::parse(*it);
        if (json.isVoid())
            continue;

        if (parsePadsArray(json, availablePads, result.description, result.notes,
                           result.replaceExisting, result.warnings, result.error)) {
            result.success = true;
            result.normalizedPayload = *it;
            return result;
        }
    }

    if (result.error.isEmpty())
        result.error = "Could not find a valid MAGDA drum pattern JSON payload in the pasted text.";
    return result;
}

}  // namespace magda
