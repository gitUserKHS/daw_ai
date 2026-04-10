#include "MidiClipWebBridge.hpp"

#include <algorithm>
#include <cmath>

namespace magda {
namespace {

constexpr double kBeatsPerBar = 4.0;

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

int pitchClassFromToken(const juce::String& token) {
    const auto upper = token.toUpperCase();
    if (upper == "C")
        return 0;
    if (upper == "C#" || upper == "DB")
        return 1;
    if (upper == "D")
        return 2;
    if (upper == "D#" || upper == "EB")
        return 3;
    if (upper == "E")
        return 4;
    if (upper == "F")
        return 5;
    if (upper == "F#" || upper == "GB")
        return 6;
    if (upper == "G")
        return 7;
    if (upper == "G#" || upper == "AB")
        return 8;
    if (upper == "A")
        return 9;
    if (upper == "A#" || upper == "BB")
        return 10;
    if (upper == "B")
        return 11;
    return -1;
}

int parseMidiNoteValue(const juce::var& value, int fallback) {
    if (value.isInt() || value.isInt64() || value.isDouble())
        return juce::jlimit(0, 127, static_cast<int>(value));

    auto text = value.toString().trim();
    if (text.isEmpty())
        return fallback;

    if (text.containsOnly("0123456789-"))
        return juce::jlimit(0, 127, text.getIntValue());

    juce::String noteToken;
    juce::String octaveToken;
    for (int i = 0; i < text.length(); ++i) {
        auto ch = text[i];
        if ((ch >= '0' && ch <= '9') || ch == '-') {
            noteToken = text.substring(0, i);
            octaveToken = text.substring(i);
            break;
        }
    }

    if (noteToken.isEmpty() || octaveToken.isEmpty())
        return fallback;

    const int pitchClass = pitchClassFromToken(noteToken);
    if (pitchClass < 0)
        return fallback;

    const int octave = octaveToken.getIntValue();
    return juce::jlimit(0, 127, (octave + 1) * 12 + pitchClass);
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

bool parseNotesArray(const juce::var& root,
                     juce::String& outDescription,
                     std::vector<MidiNote>& outNotes,
                     std::vector<ClipInfo::ChordAnnotation>& outChords,
                     bool& outReplaceExisting,
                     juce::StringArray& outWarnings,
                     juce::String& outError) {
    outDescription.clear();
    outNotes.clear();
    outChords.clear();
    outWarnings.clear();
    outError.clear();
    outReplaceExisting = true;

    const juce::Array<juce::var>* notesArray = nullptr;
    const juce::Array<juce::var>* chordsArray = nullptr;
    juce::String formatName;

    auto inspectObject = [&](const juce::DynamicObject* obj) {
        if (!obj)
            return;

        if (formatName.isEmpty())
            formatName = getString(obj->getProperty("format"));
        if (outDescription.isEmpty())
            outDescription = getString(obj->getProperty("description"),
                                       getString(obj->getProperty("label"),
                                                 getString(obj->getProperty("name"))));

        const auto mode = getString(obj->getProperty("mode"), "replace").toLowerCase();
        if (mode == "append")
            outReplaceExisting = false;

        if (!notesArray && obj->hasProperty("notes") && obj->getProperty("notes").isArray())
            notesArray = obj->getProperty("notes").getArray();
        if (!chordsArray && obj->hasProperty("chords") && obj->getProperty("chords").isArray())
            chordsArray = obj->getProperty("chords").getArray();
    };

    if (root.isArray()) {
        notesArray = root.getArray();
    } else if (const auto* obj = asObject(root)) {
        inspectObject(obj);
        for (auto nestedName : {"clip", "pattern", "result"}) {
            if (const auto* nested = asObject(obj->getProperty(nestedName)))
                inspectObject(nested);
        }
    }

    if (notesArray == nullptr) {
        outError = "MIDI clip JSON must contain a notes array.";
        return false;
    }

    if (formatName.isNotEmpty() && !formatName.equalsIgnoreCase("MAGDA_MIDI_CLIP_V1"))
        outWarnings.add("Unexpected format '" + formatName + "'. Parsed as a MIDI clip anyway.");
    if (formatName.isEmpty())
        outWarnings.add("Response omitted format. Parsed as a MIDI clip because a valid notes array was found.");

    for (const auto& noteValue : *notesArray) {
        const auto* noteObj = asObject(noteValue);
        if (!noteObj) {
            outError = "Each note entry must be a JSON object.";
            return false;
        }

        MidiNote note;
        note.noteNumber = parseMidiNoteValue(noteObj->getProperty("note"),
                                             parseMidiNoteValue(noteObj->getProperty("pitch"), 60));
        note.startBeat = getDouble(noteObj->getProperty("beat"),
                                   getDouble(noteObj->getProperty("start"),
                                             getDouble(noteObj->getProperty("startBeat"), 0.0)));
        note.lengthBeats = getDouble(noteObj->getProperty("len"),
                                     getDouble(noteObj->getProperty("length"),
                                               getDouble(noteObj->getProperty("lengthBeats"), 1.0)));
        note.velocity = juce::jlimit(1, 127, getInt(noteObj->getProperty("velocity"),
                                                    getInt(noteObj->getProperty("vel"), 100)));
        note.chordGroup = getInt(noteObj->getProperty("group"),
                                 getInt(noteObj->getProperty("chord_group"), 0));
        outNotes.push_back(note);
    }

    if (chordsArray != nullptr) {
        for (const auto& chordValue : *chordsArray) {
            const auto* chordObj = asObject(chordValue);
            if (!chordObj)
                continue;

            ClipInfo::ChordAnnotation chord;
            chord.chordName = getString(chordObj->getProperty("symbol"),
                                        getString(chordObj->getProperty("name"),
                                                  getString(chordObj->getProperty("chord"))));
            chord.beatPosition = getDouble(chordObj->getProperty("beat"),
                                           getDouble(chordObj->getProperty("start"), 0.0));
            chord.lengthBeats = getDouble(chordObj->getProperty("len"),
                                          getDouble(chordObj->getProperty("length"), 4.0));
            chord.chordGroup = getInt(chordObj->getProperty("group"), 0);
            if (chord.chordName.isNotEmpty())
                outChords.push_back(chord);
        }
    }

    if (outDescription.isEmpty())
        outDescription = "Imported clip";
    return true;
}

juce::var buildNoteVar(const MidiNote& note, int index) {
    auto* obj = new juce::DynamicObject();
    obj->setProperty("index", index);
    obj->setProperty("note", note.noteNumber);
    obj->setProperty("note_name", noteNameStandardImpl(note.noteNumber));
    obj->setProperty("beat", note.startBeat);
    obj->setProperty("len", note.lengthBeats);
    obj->setProperty("velocity", note.velocity);
    if (note.chordGroup > 0)
        obj->setProperty("group", note.chordGroup);
    return juce::var(obj);
}

juce::var buildChordVar(const ClipInfo::ChordAnnotation& chord) {
    auto* obj = new juce::DynamicObject();
    obj->setProperty("symbol", chord.chordName);
    obj->setProperty("beat", chord.beatPosition);
    obj->setProperty("len", chord.lengthBeats);
    if (chord.chordGroup > 0)
        obj->setProperty("group", chord.chordGroup);
    return juce::var(obj);
}

juce::StringArray summarizePitchClasses(const ClipInfo& clip) {
    juce::StringArray classes;
    static constexpr const char* kNames[] = {"C",  "C#", "D",  "D#", "E",  "F",
                                             "F#", "G",  "G#", "A",  "A#", "B"};
    for (const auto& note : clip.midiNotes) {
        auto name = juce::String(kNames[juce::jlimit(0, 11, note.noteNumber % 12)]);
        if (!classes.contains(name))
            classes.add(name);
    }
    return classes;
}

juce::String buildTaskPrompt(const juce::String& lowerTemplate, const juce::String& goalHint) {
    juce::String prompt;

    if (lowerTemplate.contains("counter")) {
        prompt = "Write a counter-melody that complements the clip without stepping on the main hook. Keep rhythmic contrast and leave breathing room.";
    } else if (lowerTemplate.contains("harm")) {
        prompt = "Generate chord-supporting note material for this clip. Favor musically clear voicings and include chord annotations when helpful.";
    } else if (lowerTemplate.contains("bass")) {
        prompt = "Rewrite the clip as a supportive bassline. Keep it groove-first, range-conscious, and easy to layer under drums.";
    } else if (lowerTemplate.contains("human")) {
        prompt = "Rewrite the clip into a more human-sounding phrase. Keep the idea recognizable but vary spacing, accents, and note lengths.";
    } else if (lowerTemplate.contains("user")) {
        prompt = "Follow the user's goal closely while staying compatible with the current clip context.";
    } else {
        prompt = "Create a variation of the current MIDI clip that keeps the identity recognizable while adding freshness and momentum.";
    }

    if (goalHint.isNotEmpty())
        prompt << "\n\nUser goal: " << goalHint.trim();

    return prompt;
}

}  // namespace

juce::StringArray MidiClipWebBridge::getPromptTemplateNames() {
    return {"Melody Variation", "Counter Melody", "Harmonize / Chord Support",
            "Bassline Rewrite", "Humanized Phrase", "Follow User Prompt"};
}

juce::String MidiClipWebBridge::noteNameStandard(int midiNote) {
    return noteNameStandardImpl(midiNote);
}

juce::String MidiClipWebBridge::exportClipBrief(const ClipInfo& clip,
                                                const juce::String& goalHint) {
    juce::Array<juce::var> noteArray;
    int lowest = 127;
    int highest = 0;
    int velocityTotal = 0;
    for (int i = 0; i < static_cast<int>(clip.midiNotes.size()); ++i) {
        const auto& note = clip.midiNotes[static_cast<size_t>(i)];
        noteArray.add(buildNoteVar(note, i));
        lowest = std::min(lowest, note.noteNumber);
        highest = std::max(highest, note.noteNumber);
        velocityTotal += note.velocity;
    }

    juce::Array<juce::var> chordArray;
    for (const auto& chord : clip.chordAnnotations)
        chordArray.add(buildChordVar(chord));

    const double lengthBeats = clip.lengthBeats > 0.0 ? clip.lengthBeats : 16.0;
    const double lengthBars = juce::jmax(0.25, lengthBeats / kBeatsPerBar);
    const double density = clip.midiNotes.empty() ? 0.0 : static_cast<double>(clip.midiNotes.size()) / lengthBars;
    const double avgVelocity = clip.midiNotes.empty() ? 0.0 : static_cast<double>(velocityTotal) / clip.midiNotes.size();

    auto* root = new juce::DynamicObject();
    root->setProperty("format", "MAGDA_MIDI_CLIP_BRIEF_V1");

    auto* clipObj = new juce::DynamicObject();
    clipObj->setProperty("clip_id", clip.id);
    clipObj->setProperty("track_id", clip.trackId);
    clipObj->setProperty("name", clip.name.isNotEmpty() ? clip.name : juce::String("MIDI Clip"));
    clipObj->setProperty("length_beats", lengthBeats);
    clipObj->setProperty("length_bars", lengthBars);
    clipObj->setProperty("start_bar", (clip.startBeats / kBeatsPerBar) + 1.0);
    clipObj->setProperty("note_count", static_cast<int>(clip.midiNotes.size()));
    clipObj->setProperty("chord_count", static_cast<int>(clip.chordAnnotations.size()));
    if (!clip.midiNotes.empty()) {
        clipObj->setProperty("note_range", noteNameStandardImpl(lowest) + "-" + noteNameStandardImpl(highest));
        clipObj->setProperty("average_velocity", avgVelocity);
    }
    clipObj->setProperty("density_notes_per_bar", density);
    clipObj->setProperty("pitch_classes", makeStringArrayVar(summarizePitchClasses(clip)));
    root->setProperty("clip", juce::var(clipObj));

    root->setProperty("notes", juce::var(noteArray));
    root->setProperty("chords", juce::var(chordArray));
    root->setProperty(
        "goal",
        goalHint.isNotEmpty() ? goalHint
                              : juce::String("Generate a useful FL-style MIDI idea that fits this clip context."));

    return juce::JSON::toString(juce::var(root), true);
}

juce::String MidiClipWebBridge::createPrompt(const juce::String& templateName,
                                             const ClipInfo& clip,
                                             const juce::String& goalHint) {
    juce::String prompt = "You are collaborating on a MAGDA piano-roll MIDI clip.\n\n";
    prompt << buildTaskPrompt(templateName.toLowerCase(), goalHint) << "\n\n";
    prompt << R"PROMPT(Output requirements:
- Return only valid JSON (no markdown fences, no prose, no explanations)
- Use format: MAGDA_MIDI_CLIP_V1
- Include a short description field
- Include a mode field set to either "replace" or "append"
- Include a notes array
- Optional: include chords array if harmonic labels help

JSON shape:
{
  "format": "MAGDA_MIDI_CLIP_V1",
  "description": "short label",
  "mode": "replace",
  "notes": [
    {"note": 60, "beat": 0, "len": 1, "velocity": 100}
  ],
  "chords": [
    {"symbol": "Dm7", "beat": 0, "len": 4}
  ]
}

Guidance:
- Respect the clip length and phrase shape from the brief
- Keep notes inside a playable range for the clip role
- Use rhythm intentionally; do not fill every subdivision unless the brief suggests it
- If you add chords, keep them compatible with the note material
)PROMPT";
    prompt << "\nCurrent clip brief:\n" << exportClipBrief(clip, goalHint).trim() << "\n";
    return prompt.trim();
}

MidiClipImportResult MidiClipWebBridge::parseClipResponse(const juce::String& input) {
    MidiClipImportResult result;
    result.normalizedPayload = normalizeInput(input);
    if (result.normalizedPayload.isEmpty()) {
        result.error = "No MIDI clip text was provided.";
        return result;
    }

    auto candidates = extractJsonCandidates(result.normalizedPayload);
    const auto trimmedPayload = result.normalizedPayload.trim();
    if (candidates.empty() && (trimmedPayload.startsWithChar('{') || trimmedPayload.startsWithChar('[')))
        candidates.push_back(trimmedPayload);

    for (auto it = candidates.rbegin(); it != candidates.rend(); ++it) {
        auto json = juce::JSON::parse(*it);
        if (json.isVoid())
            continue;

        if (parseNotesArray(json, result.description, result.notes, result.chordAnnotations,
                            result.replaceExisting, result.warnings, result.error)) {
            result.success = true;
            result.normalizedPayload = *it;
            return result;
        }
    }

    if (result.error.isEmpty())
        result.error = "Could not find a valid MAGDA MIDI clip JSON payload in the pasted text.";
    return result;
}

}  // namespace magda
