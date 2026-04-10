#include "WebCopilotImportParser.hpp"

#include <unordered_set>

#include "../../../agents/compact_executor.hpp"
#include "../../../agents/dsl_interpreter.hpp"
#include "../../core/ClipManager.hpp"
#include "../../core/SelectionManager.hpp"
#include "../../core/TrackManager.hpp"
#include "../ProjectManager.hpp"

namespace magda {
namespace {

constexpr double kBeatsPerBar = 4.0;

bool looksLikeCompactLine(const juce::String& lineUpper) {
    static const juce::StringArray ops = {"TRACK",  "DEL",   "MUTE",   "SOLO", "SET",
                                          "CLIP",   "FX",    "SELECT", "ARP",  "CHORD",
                                          "NOTE",   "MAGDA_COMPACT_V1"};
    for (const auto& op : ops) {
        if (lineUpper == op || lineUpper.startsWith(op + " "))
            return true;
    }
    return false;
}

bool looksLikeCompact(const juce::String& firstLineUpper) {
    return looksLikeCompactLine(firstLineUpper);
}

bool looksLikeDslLine(const juce::String& line) {
    const auto trimmed = line.trim();
    if (trimmed.isEmpty())
        return true;
    if (trimmed.equalsIgnoreCase("MAGDA_DSL_V1"))
        return true;
    return trimmed.contains("track(") || trimmed.contains(".clip.") ||
           trimmed.contains("fx.add") || trimmed.contains(".track.set(") ||
           trimmed.contains("select(") || trimmed.contains("clip(");
}

juce::String stripHeader(const juce::String& text, const juce::String& header) {
    juce::StringArray lines;
    lines.addLines(text);

    juce::StringArray filtered;
    bool removed = false;
    for (const auto& rawLine : lines) {
        auto line = rawLine.trim();
        if (!removed && line.equalsIgnoreCase(header)) {
            removed = true;
            continue;
        }
        filtered.add(rawLine);
    }
    return filtered.joinIntoString("\n").trim();
}

int findRelevantStartLine(const juce::StringArray& lines, WebCopilotInputFormat format) {
    for (int i = 0; i < lines.size(); ++i) {
        const auto trimmed = lines[i].trim();
        if (trimmed.isEmpty())
            continue;

        const auto upper = trimmed.toUpperCase();
        switch (format) {
            case WebCopilotInputFormat::CompactV1:
                if (upper == "MAGDA_COMPACT_V1" || looksLikeCompact(upper))
                    return i;
                break;
            case WebCopilotInputFormat::DslV1:
                if (upper == "MAGDA_DSL_V1" || looksLikeDslLine(trimmed))
                    return i;
                break;
            case WebCopilotInputFormat::JsonV1:
                if (upper == "MAGDA_IMPORT_JSON_V1" || trimmed.startsWithChar('{') ||
                    trimmed.startsWithChar('['))
                    return i;
                break;
            case WebCopilotInputFormat::Unknown:
                break;
        }
    }
    return -1;
}

juce::String extractBalancedJson(const juce::String& text) {
    const int objectPos = text.indexOfChar('{');
    const int arrayPos = text.indexOfChar('[');

    int start = -1;
    juce::juce_wchar open = 0;
    juce::juce_wchar close = 0;

    if (objectPos >= 0 && (arrayPos < 0 || objectPos < arrayPos)) {
        start = objectPos;
        open = '{';
        close = '}';
    } else if (arrayPos >= 0) {
        start = arrayPos;
        open = '[';
        close = ']';
    }

    if (start < 0)
        return text.trim();

    bool inString = false;
    bool escaped = false;
    int depth = 0;
    for (int i = start; i < text.length(); ++i) {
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

        if (ch == open)
            ++depth;
        else if (ch == close) {
            --depth;
            if (depth == 0)
                return text.substring(start, i + 1).trim();
        }
    }

    return text.substring(start).trim();
}

juce::String trimToRelevantSection(const juce::String& text, WebCopilotInputFormat format) {
    juce::StringArray lines;
    lines.addLines(text);
    const int start = findRelevantStartLine(lines, format);
    if (start < 0)
        return text.trim();

    juce::StringArray kept;
    bool started = false;
    for (int i = start; i < lines.size(); ++i) {
        const auto rawLine = lines[i];
        const auto trimmed = rawLine.trim();

        if (!started && trimmed.isEmpty())
            continue;
        started = true;

        if (format == WebCopilotInputFormat::CompactV1) {
            if (trimmed.isNotEmpty() && !looksLikeCompactLine(trimmed.toUpperCase()))
                break;
            kept.add(rawLine.trimEnd());
            continue;
        }

        if (format == WebCopilotInputFormat::DslV1) {
            if (trimmed.isNotEmpty() && !looksLikeDslLine(trimmed))
                break;
            kept.add(rawLine.trimEnd());
            continue;
        }

        kept.add(rawLine.trimEnd());
    }

    auto result = kept.joinIntoString("\n").trim();
    if (format == WebCopilotInputFormat::JsonV1)
        return extractBalancedJson(stripHeader(result, "MAGDA_IMPORT_JSON_V1"));
    return result;
}

juce::String describeTrackRef(const TrackRef& ref) {
    if (ref.implicit)
        return "current track";
    if (ref.id > 0)
        return "track #" + juce::String(ref.id);
    if (ref.name.isNotEmpty())
        return "track '" + ref.name + "'";
    return "track";
}

void addTargetTrack(ImportPreview& preview, const juce::String& trackName) {
    if (trackName.isNotEmpty() && !preview.targetTracks.contains(trackName))
        preview.targetTracks.add(trackName);
}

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

void addInstructionDescription(const Instruction& inst, ImportPreview& preview) {
    switch (inst.opcode) {
        case OpCode::Track: {
            const auto& op = std::get<TrackOp>(inst.payload);
            ++preview.trackCreates;
            if (op.fxAlias.isNotEmpty()) {
                preview.actions.add("Create track from FX alias '" + op.fxAlias + "'");
                addTargetTrack(preview, op.name.isNotEmpty() ? op.name : op.fxAlias);
            } else {
                preview.actions.add("Create track '" + op.name + "'");
                addTargetTrack(preview, op.name);
            }
            break;
        }
        case OpCode::Del: {
            const auto& op = std::get<DelOp>(inst.payload);
            preview.actions.add("Delete " + describeTrackRef(op.target));
            preview.destructive = true;
            if (op.target.name.isNotEmpty())
                addTargetTrack(preview, op.target.name);
            break;
        }
        case OpCode::Mute: {
            const auto& op = std::get<MuteOp>(inst.payload);
            preview.actions.add("Mute track '" + op.name + "'");
            addTargetTrack(preview, op.name);
            break;
        }
        case OpCode::Solo: {
            const auto& op = std::get<SoloOp>(inst.payload);
            preview.actions.add("Solo track '" + op.name + "'");
            addTargetTrack(preview, op.name);
            break;
        }
        case OpCode::Set: {
            const auto& op = std::get<SetOp>(inst.payload);
            juce::StringArray propNames;
            for (const auto& key : op.props.getAllKeys())
                propNames.add(key);
            preview.actions.add("Set properties on " + describeTrackRef(op.target) +
                                (propNames.isEmpty() ? juce::String() : " (" + propNames.joinIntoString(", ") + ")"));
            if (op.target.name.isNotEmpty())
                addTargetTrack(preview, op.target.name);
            break;
        }
        case OpCode::Clip: {
            const auto& op = std::get<ClipOp>(inst.payload);
            ++preview.clipCreates;
            preview.actions.add("Create MIDI clip on " + describeTrackRef(op.target) + " at bar " +
                                trimFloat(op.bar) + " for " + trimFloat(op.lengthBars) + " bars");
            if (op.target.name.isNotEmpty())
                addTargetTrack(preview, op.target.name);
            break;
        }
        case OpCode::Fx: {
            const auto& op = std::get<FxOp>(inst.payload);
            ++preview.fxAdds;
            preview.actions.add("Add FX '" + op.fxName + "' to " + describeTrackRef(op.target));
            if (op.target.name.isNotEmpty())
                addTargetTrack(preview, op.target.name);
            break;
        }
        case OpCode::Select: {
            const auto& op = std::get<SelectOp>(inst.payload);
            preview.actions.add("Select " + juce::String(op.target == SelectOp::Target::Clips ? "clips" : "tracks"));
            break;
        }
        case OpCode::Arp: {
            const auto& op = std::get<ArpOp>(inst.payload);
            ++preview.arpAdds;
            preview.actions.add("Add arpeggio " + op.root + op.quality + " at beat " + trimFloat(op.beat));
            break;
        }
        case OpCode::Chord: {
            const auto& op = std::get<ChordOp>(inst.payload);
            ++preview.chordAdds;
            preview.actions.add("Add chord " + op.root + op.quality + " at beat " + trimFloat(op.beat));
            break;
        }
        case OpCode::Note: {
            const auto& op = std::get<NoteOp>(inst.payload);
            ++preview.noteAdds;
            preview.actions.add("Add note " + op.pitch + " at beat " + trimFloat(op.beat));
            break;
        }
    }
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

bool getBool(const juce::var& value, bool fallback = false) {
    if (value.isBool())
        return static_cast<bool>(value);
    auto text = value.toString().trim().toLowerCase();
    if (text == "true" || text == "1")
        return true;
    if (text == "false" || text == "0")
        return false;
    return fallback;
}

TrackRef parseTrackRefToken(const juce::String& token) {
    TrackRef ref;
    auto trimmed = token.trim();
    if (trimmed.isEmpty()) {
        ref.implicit = true;
        return ref;
    }
    if (trimmed.startsWithChar('@'))
        trimmed = trimmed.substring(1);
    if (trimmed.containsOnly("0123456789"))
        ref.id = trimmed.getIntValue();
    else
        ref.name = trimmed;
    return ref;
}

TrackRef parseTrackRefVar(const juce::var& value, const juce::String& fallbackName = {}) {
    if (value.isVoid() || value.isUndefined()) {
        if (fallbackName.isNotEmpty())
            return TrackRef{-1, fallbackName, false};
        return TrackRef{-1, {}, true};
    }

    if (value.isInt() || value.isInt64() || value.isDouble())
        return TrackRef{static_cast<int>(value), {}, false};

    auto text = getString(value);
    if (text.isNotEmpty())
        return parseTrackRefToken(text);

    if (fallbackName.isNotEmpty())
        return TrackRef{-1, fallbackName, false};
    return TrackRef{-1, {}, true};
}

TrackRef parseTrackRefFromObject(const juce::DynamicObject& object,
                                 const juce::String& fallbackName = {}) {
    if (object.hasProperty("track_ref"))
        return parseTrackRefVar(object.getProperty("track_ref"), fallbackName);
    if (object.hasProperty("target_track"))
        return parseTrackRefVar(object.getProperty("target_track"), fallbackName);
    if (object.hasProperty("track"))
        return parseTrackRefVar(object.getProperty("track"), fallbackName);
    if (object.hasProperty("name") && fallbackName.isEmpty())
        return parseTrackRefVar(object.getProperty("name"));
    return parseTrackRefVar(juce::var(), fallbackName);
}

bool appendNoteInstruction(const juce::DynamicObject& noteObj, std::vector<Instruction>& out,
                           juce::String& error) {
    NoteOp op;
    op.pitch = getString(noteObj.getProperty("pitch"));
    if (op.pitch.isEmpty())
        op.pitch = getString(noteObj.getProperty("note"));
    if (op.pitch.isEmpty()) {
        error = "NOTE JSON entry requires pitch or note.";
        return false;
    }
    op.beat = getDouble(noteObj.getProperty("beat"), 0.0);
    op.length = getDouble(noteObj.getProperty("length"),
                          getDouble(noteObj.getProperty("length_beats"), 1.0));
    if (noteObj.hasProperty("velocity"))
        op.velocity = getInt(noteObj.getProperty("velocity"), -1);
    else if (noteObj.hasProperty("vel"))
        op.velocity = getInt(noteObj.getProperty("vel"), -1);
    out.push_back({OpCode::Note, op});
    return true;
}

bool appendChordInstruction(const juce::DynamicObject& chordObj, std::vector<Instruction>& out,
                            juce::String& error) {
    ChordOp op;
    op.root = getString(chordObj.getProperty("root"));
    if (op.root.isEmpty())
        op.root = getString(chordObj.getProperty("pitch"));
    if (op.root.isEmpty()) {
        error = "CHORD JSON entry requires root or pitch.";
        return false;
    }
    op.quality = getString(chordObj.getProperty("quality"));
    if (op.quality.isEmpty())
        op.quality = getString(chordObj.getProperty("type"), "maj");
    op.beat = getDouble(chordObj.getProperty("beat"), 0.0);
    op.length = getDouble(chordObj.getProperty("length"),
                          getDouble(chordObj.getProperty("length_beats"), 4.0));
    if (chordObj.hasProperty("velocity"))
        op.velocity = getInt(chordObj.getProperty("velocity"), -1);
    else if (chordObj.hasProperty("vel"))
        op.velocity = getInt(chordObj.getProperty("vel"), -1);
    out.push_back({OpCode::Chord, op});
    return true;
}

bool appendArpInstruction(const juce::DynamicObject& arpObj, std::vector<Instruction>& out,
                          juce::String& error) {
    ArpOp op;
    op.root = getString(arpObj.getProperty("root"));
    if (op.root.isEmpty())
        op.root = getString(arpObj.getProperty("pitch"));
    if (op.root.isEmpty()) {
        error = "ARP JSON entry requires root or pitch.";
        return false;
    }
    op.quality = getString(arpObj.getProperty("quality"), getString(arpObj.getProperty("type"), "maj"));
    op.beat = getDouble(arpObj.getProperty("beat"), 0.0);
    op.step = getDouble(arpObj.getProperty("step"), 0.5);
    op.beats = getDouble(arpObj.getProperty("beats"),
                         getDouble(arpObj.getProperty("length_beats"), -1.0));
    out.push_back({OpCode::Arp, op});
    return true;
}

bool appendPropsInstruction(const juce::var& propsVar, const TrackRef& target,
                            std::vector<Instruction>& out) {
    const auto* propsObj = asObject(propsVar);
    if (propsObj == nullptr)
        return false;

    SetOp setOp;
    setOp.target = target;
    const auto& props = propsObj->getProperties();
    for (int i = 0; i < props.size(); ++i) {
        const auto key = props.getName(i);
        setOp.props.set(key.toString(), props.getValueAt(i).toString());
    }

    if (setOp.props.size() == 0)
        return false;

    out.push_back({OpCode::Set, setOp});
    return true;
}

bool appendFxInstructions(const juce::var& fxVar, const TrackRef& target,
                          std::vector<Instruction>& out) {
    if (fxVar.isArray()) {
        auto* arr = fxVar.getArray();
        bool added = false;
        for (const auto& entry : *arr) {
            auto fxName = getString(entry);
            if (fxName.isEmpty())
                continue;
            out.push_back({OpCode::Fx, FxOp{target, fxName}});
            added = true;
        }
        return added;
    }

    auto fxName = getString(fxVar);
    if (fxName.isEmpty())
        return false;
    out.push_back({OpCode::Fx, FxOp{target, fxName}});
    return true;
}

bool appendClipBundle(const juce::DynamicObject& clipObj, const TrackRef& defaultTarget,
                      std::vector<Instruction>& out, juce::String& error) {
    TrackRef target = parseTrackRefFromObject(clipObj, defaultTarget.name);
    if (target.implicit && !defaultTarget.implicit)
        target = defaultTarget;

    ClipOp clipOp;
    clipOp.target = target;
    clipOp.bar = getDouble(clipObj.getProperty("bar"), 1.0);
    clipOp.lengthBars = getDouble(clipObj.getProperty("length_bars"),
                                  getDouble(clipObj.getProperty("lengthBars"), 4.0));
    clipOp.name = getString(clipObj.getProperty("name"));
    out.push_back({OpCode::Clip, clipOp});

    const auto appendArrayObjects = [&out, &error](const juce::var& var,
                                                   auto appendFn) -> bool {
        if (!var.isArray())
            return true;
        auto* arr = var.getArray();
        for (const auto& entry : *arr) {
            const auto* entryObj = asObject(entry);
            if (entryObj == nullptr) {
                error = "Expected an array of JSON objects inside a clip bundle.";
                return false;
            }
            if (!appendFn(*entryObj, out, error))
                return false;
        }
        return true;
    };

    if (!appendArrayObjects(clipObj.getProperty("notes"), appendNoteInstruction))
        return false;
    if (!appendArrayObjects(clipObj.getProperty("chords"), appendChordInstruction))
        return false;
    if (!appendArrayObjects(clipObj.getProperty("arps"), appendArpInstruction))
        return false;

    return true;
}

bool appendSimpleBundle(const juce::DynamicObject& rootObj, std::vector<Instruction>& out,
                        juce::String& error) {
    const auto rootTarget = parseTrackRefFromObject(rootObj);
    const auto targetName = rootTarget.name;

    const bool createTrack = getBool(rootObj.getProperty("create_track")) ||
                             getBool(rootObj.getProperty("ensure_track"));
    if (createTrack) {
        TrackOp trackOp;
        trackOp.name = targetName.isNotEmpty() ? targetName : getString(rootObj.getProperty("name"));
        if (trackOp.name.isEmpty()) {
            error = "JSON import requested create_track but no track name was provided.";
            return false;
        }
        out.push_back({OpCode::Track, trackOp});
    }

    appendPropsInstruction(rootObj.getProperty("props"),
                           targetName.isNotEmpty() ? TrackRef{-1, targetName, false} : rootTarget,
                           out);
    appendFxInstructions(rootObj.getProperty("fx"),
                         targetName.isNotEmpty() ? TrackRef{-1, targetName, false} : rootTarget, out);

    const auto appendClipArrays = [&](const juce::var& clipsVar) -> bool {
        if (!clipsVar.isArray())
            return true;
        auto* arr = clipsVar.getArray();
        for (const auto& entry : *arr) {
            const auto* clipObj = asObject(entry);
            if (clipObj == nullptr) {
                error = "clips must contain JSON objects.";
                return false;
            }
            if (!appendClipBundle(*clipObj,
                                  targetName.isNotEmpty() ? TrackRef{-1, targetName, false} : rootTarget,
                                  out, error)) {
                return false;
            }
        }
        return true;
    };

    if (const auto* clipObj = asObject(rootObj.getProperty("clip"))) {
        if (!appendClipBundle(*clipObj,
                              targetName.isNotEmpty() ? TrackRef{-1, targetName, false} : rootTarget,
                              out, error)) {
            return false;
        }
    } else if (!appendClipArrays(rootObj.getProperty("clips"))) {
        return false;
    } else {
        const bool hasNoteMaterial = rootObj.getProperty("notes").isArray() ||
                                     rootObj.getProperty("chords").isArray() ||
                                     rootObj.getProperty("arps").isArray();
        if (hasNoteMaterial) {
            juce::DynamicObject implicitClip;
            implicitClip.setProperty("bar", getDouble(rootObj.getProperty("bar"), 1.0));
            implicitClip.setProperty("length_bars",
                                     getDouble(rootObj.getProperty("length_bars"), 4.0));
            implicitClip.setProperty("name", getString(rootObj.getProperty("clip_name")));
            implicitClip.setProperty("notes", rootObj.getProperty("notes"));
            implicitClip.setProperty("chords", rootObj.getProperty("chords"));
            implicitClip.setProperty("arps", rootObj.getProperty("arps"));
            if (!appendClipBundle(implicitClip,
                                  targetName.isNotEmpty() ? TrackRef{-1, targetName, false} : rootTarget,
                                  out, error)) {
                return false;
            }
        }
    }

    return !out.empty();
}

bool appendTrackBundle(const juce::DynamicObject& trackObj, std::vector<Instruction>& out,
                       juce::String& error) {
    const auto trackName = getString(trackObj.getProperty("name"),
                                     getString(trackObj.getProperty("target_track")));
    if (trackName.isEmpty()) {
        error = "Each track JSON bundle requires a name or target_track.";
        return false;
    }

    const bool createTrack = getBool(trackObj.getProperty("create_track")) ||
                             getBool(trackObj.getProperty("create")) ||
                             getBool(trackObj.getProperty("ensure_track"));

    if (createTrack)
        out.push_back({OpCode::Track, TrackOp{trackName, {}}});

    const TrackRef target{-1, trackName, false};
    appendPropsInstruction(trackObj.getProperty("props"), target, out);
    appendFxInstructions(trackObj.getProperty("fx"), target, out);

    if (const auto* clipObj = asObject(trackObj.getProperty("clip"))) {
        if (!appendClipBundle(*clipObj, target, out, error))
            return false;
    }

    if (trackObj.getProperty("clips").isArray()) {
        auto* arr = trackObj.getProperty("clips").getArray();
        for (const auto& entry : *arr) {
            const auto* clipObj = asObject(entry);
            if (clipObj == nullptr) {
                error = "tracks[].clips must contain JSON objects.";
                return false;
            }
            if (!appendClipBundle(*clipObj, target, out, error))
                return false;
        }
    }

    return true;
}

bool appendInstructionObject(const juce::DynamicObject& object, std::vector<Instruction>& out,
                             juce::String& error) {
    auto op = getString(object.getProperty("op"), getString(object.getProperty("type"))).toLowerCase();
    if (op.isEmpty()) {
        error = "JSON instruction object requires an op or type field.";
        return false;
    }

    if (op == "track") {
        TrackOp trackOp;
        trackOp.name = getString(object.getProperty("name"));
        trackOp.fxAlias = getString(object.getProperty("fx_alias"));
        if (trackOp.name.isEmpty() && trackOp.fxAlias.isEmpty()) {
            error = "track instruction requires name or fx_alias.";
            return false;
        }
        out.push_back({OpCode::Track, trackOp});
        return true;
    }

    if (op == "del" || op == "delete_track") {
        DelOp delOp;
        delOp.target = parseTrackRefFromObject(object);
        out.push_back({OpCode::Del, delOp});
        return true;
    }

    if (op == "mute") {
        auto name = getString(object.getProperty("name"), getString(object.getProperty("target_track")));
        if (name.isEmpty()) {
            error = "mute instruction requires name or target_track.";
            return false;
        }
        out.push_back({OpCode::Mute, MuteOp{name}});
        return true;
    }

    if (op == "solo") {
        auto name = getString(object.getProperty("name"), getString(object.getProperty("target_track")));
        if (name.isEmpty()) {
            error = "solo instruction requires name or target_track.";
            return false;
        }
        out.push_back({OpCode::Solo, SoloOp{name}});
        return true;
    }

    if (op == "set") {
        SetOp setOp;
        setOp.target = parseTrackRefFromObject(object);
        if (!appendPropsInstruction(object.getProperty("props"), setOp.target, out)) {
            error = "set instruction requires a props object.";
            return false;
        }
        return true;
    }

    if (op == "clip") {
        ClipOp clipOp;
        clipOp.target = parseTrackRefFromObject(object);
        clipOp.bar = getDouble(object.getProperty("bar"), 1.0);
        clipOp.lengthBars = getDouble(object.getProperty("length_bars"), 4.0);
        clipOp.name = getString(object.getProperty("name"));
        out.push_back({OpCode::Clip, clipOp});
        return true;
    }

    if (op == "fx") {
        auto fxName = getString(object.getProperty("fx"), getString(object.getProperty("name")));
        if (fxName.isEmpty()) {
            error = "fx instruction requires fx or name.";
            return false;
        }
        out.push_back({OpCode::Fx, FxOp{parseTrackRefFromObject(object), fxName}});
        return true;
    }

    if (op == "select") {
        SelectOp selectOp;
        auto target = getString(object.getProperty("target"), "clips").toLowerCase();
        selectOp.target = target == "tracks" ? SelectOp::Target::Tracks : SelectOp::Target::Clips;
        selectOp.field = getString(object.getProperty("field"));
        selectOp.op = getString(object.getProperty("operator"), getString(object.getProperty("op_compare")));
        selectOp.value = getString(object.getProperty("value"));
        out.push_back({OpCode::Select, selectOp});
        return true;
    }

    if (op == "note")
        return appendNoteInstruction(object, out, error);
    if (op == "chord")
        return appendChordInstruction(object, out, error);
    if (op == "arp")
        return appendArpInstruction(object, out, error);

    error = "Unsupported JSON instruction op: " + op;
    return false;
}

bool parseJsonToInstructions(const juce::String& jsonPayload, std::vector<Instruction>& out,
                             juce::String& error) {
    out.clear();
    error.clear();

    auto json = juce::JSON::parse(jsonPayload);
    if (json.isVoid()) {
        error = "Could not parse MAGDA_IMPORT_JSON_V1 payload.";
        return false;
    }

    if (json.isArray()) {
        auto* arr = json.getArray();
        for (const auto& entry : *arr) {
            const auto* obj = asObject(entry);
            if (obj == nullptr) {
                error = "Top-level JSON array entries must be objects.";
                return false;
            }
            if (!appendInstructionObject(*obj, out, error))
                return false;
        }
        return !out.empty();
    }

    const auto* rootObj = asObject(json);
    if (rootObj == nullptr) {
        error = "JSON payload must be an object or an array.";
        return false;
    }

    if (rootObj->getProperty("instructions").isArray()) {
        auto* arr = rootObj->getProperty("instructions").getArray();
        for (const auto& entry : *arr) {
            const auto* obj = asObject(entry);
            if (obj == nullptr) {
                error = "instructions must contain JSON objects.";
                return false;
            }
            if (!appendInstructionObject(*obj, out, error))
                return false;
        }
        return !out.empty();
    }

    if (rootObj->getProperty("tracks").isArray()) {
        auto* arr = rootObj->getProperty("tracks").getArray();
        for (const auto& entry : *arr) {
            const auto* obj = asObject(entry);
            if (obj == nullptr) {
                error = "tracks must contain JSON objects.";
                return false;
            }
            if (!appendTrackBundle(*obj, out, error))
                return false;
        }
        return !out.empty();
    }

    if (appendSimpleBundle(*rootObj, out, error))
        return true;

    if (error.isEmpty())
        error = "JSON import payload did not contain any executable MAGDA instructions.";
    return false;
}

int findExistingTrackId(const TrackRef& ref) {
    auto& trackManager = TrackManager::getInstance();
    if (ref.isById()) {
        const int index = ref.id - 1;
        if (index >= 0 && index < trackManager.getNumTracks())
            return trackManager.getTracks()[static_cast<size_t>(index)].id;
        return INVALID_TRACK_ID;
    }

    if (ref.name.isNotEmpty()) {
        for (const auto& track : trackManager.getTracks()) {
            if (track.name.equalsIgnoreCase(ref.name))
                return track.id;
        }
    }

    return INVALID_TRACK_ID;
}

juce::String findExistingTrackName(const TrackRef& ref) {
    if (ref.name.isNotEmpty())
        return ref.name;
    if (const auto* track = TrackManager::getInstance().getTrack(findExistingTrackId(ref)))
        return track->name;
    return {};
}

bool hasInitialTrackContext() {
    auto& selection = SelectionManager::getInstance();
    if (selection.getSelectedTrack() != INVALID_TRACK_ID && selection.getSelectedTrack() != MASTER_TRACK_ID)
        return true;
    if (selection.getSelectedClip() != INVALID_CLIP_ID)
        return true;
    return !selection.getSelectedTracks().empty() || !selection.getSelectedClips().empty();
}

double currentTempo() {
    return juce::jmax(1.0, ProjectManager::getInstance().getCurrentProjectInfo().tempo);
}

double barsToTime(double bar) {
    return (bar - 1.0) * kBeatsPerBar * 60.0 / currentTempo();
}

void addPreviewWarnings(const std::vector<Instruction>& instructions, ImportPreview& preview) {
    auto& trackManager = TrackManager::getInstance();
    auto& clipManager = ClipManager::getInstance();
    std::unordered_set<std::string> pendingTrackCreates;
    bool hasTrackContext = hasInitialTrackContext();

    for (const auto& inst : instructions) {
        switch (inst.opcode) {
            case OpCode::Track: {
                const auto& op = std::get<TrackOp>(inst.payload);
                const auto trackName = op.name.isNotEmpty() ? op.name : op.fxAlias;
                if (trackName.isNotEmpty()) {
                    if (findExistingTrackId(TrackRef{-1, trackName, false}) != INVALID_TRACK_ID)
                        preview.warnings.add("A track named '" + trackName + "' already exists. This import will create another one.");
                    pendingTrackCreates.insert(trackName.toStdString());
                    hasTrackContext = true;
                }
                break;
            }
            case OpCode::Clip: {
                const auto& op = std::get<ClipOp>(inst.payload);
                if (op.target.implicit) {
                    if (!hasTrackContext)
                        preview.warnings.add("A CLIP instruction uses the current track context, but no current track is guaranteed from the preview.");
                    break;
                }

                auto targetName = findExistingTrackName(op.target);
                if (op.target.name.isNotEmpty())
                    targetName = op.target.name;
                const bool pendingCreate = targetName.isNotEmpty() && pendingTrackCreates.count(targetName.toStdString()) > 0;
                const int trackId = findExistingTrackId(op.target);
                if (trackId == INVALID_TRACK_ID && !pendingCreate) {
                    preview.warnings.add("Target " + describeTrackRef(op.target) + " does not currently exist.");
                    break;
                }
                hasTrackContext = true;

                if (trackId != INVALID_TRACK_ID) {
                    const double startTime = barsToTime(op.bar);
                    const double endTime = barsToTime(op.bar + op.lengthBars);
                    const auto overlaps = clipManager.getClipsInRange(trackId, startTime, endTime);
                    if (!overlaps.empty()) {
                        const auto trackNameForWarning = targetName.isNotEmpty() ? targetName : juce::String("#") + juce::String(op.target.id);
                        preview.warnings.add("Clip target '" + trackNameForWarning +
                                             "' already has " + juce::String(static_cast<int>(overlaps.size())) +
                                             " overlapping arrangement clip(s) in that range.");
                    }
                }
                break;
            }
            case OpCode::Fx: {
                const auto& op = std::get<FxOp>(inst.payload);
                if (op.target.implicit && !hasTrackContext)
                    preview.warnings.add("An FX instruction uses the current track context, but no current track is guaranteed from the preview.");
                if (!op.target.implicit)
                    hasTrackContext = true;
                break;
            }
            case OpCode::Set: {
                const auto& op = std::get<SetOp>(inst.payload);
                if (op.target.implicit && !hasTrackContext)
                    preview.warnings.add("A SET instruction uses the current track context, but no current track is guaranteed from the preview.");
                if (!op.target.implicit)
                    hasTrackContext = true;
                break;
            }
            default:
                break;
        }
    }

    if (preview.format == WebCopilotInputFormat::JsonV1 && preview.compactInstructions.empty())
        preview.warnings.add("JSON import parsed, but it produced no compact instructions.");

    juce::ignoreUnused(trackManager);
}

void populatePreviewFromInstructions(const std::vector<Instruction>& instructions,
                                     ImportPreview& preview) {
    preview.compactInstructions = instructions;
    for (const auto& inst : preview.compactInstructions)
        addInstructionDescription(inst, preview);
    addPreviewWarnings(preview.compactInstructions, preview);
}

int deleteOverlappingClips(const std::vector<Instruction>& instructions, juce::StringArray& log) {
    auto& clipManager = ClipManager::getInstance();
    std::unordered_set<ClipId> deleted;
    int totalDeleted = 0;

    for (const auto& inst : instructions) {
        if (inst.opcode != OpCode::Clip)
            continue;
        const auto& op = std::get<ClipOp>(inst.payload);
        if (op.target.implicit)
            continue;

        const int trackId = findExistingTrackId(op.target);
        if (trackId == INVALID_TRACK_ID)
            continue;

        const double startTime = barsToTime(op.bar);
        const double endTime = barsToTime(op.bar + op.lengthBars);
        const auto overlapping = clipManager.getClipsInRange(trackId, startTime, endTime);
        for (auto clipId : overlapping) {
            if (deleted.insert(clipId).second) {
                clipManager.deleteClip(clipId);
                ++totalDeleted;
            }
        }
    }

    if (totalDeleted > 0)
        log.add("Deleted " + juce::String(totalDeleted) + " overlapping clip(s) before applying new import.");
    return totalDeleted;
}

}  // namespace

juce::String WebCopilotImportParser::normalizeInput(const juce::String& input) {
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

juce::String WebCopilotImportParser::detectFormatName(const juce::String& input) {
    auto normalized = normalizeInput(input);
    if (normalized.isEmpty())
        return {};

    juce::StringArray lines;
    lines.addLines(normalized);

    if (findRelevantStartLine(lines, WebCopilotInputFormat::CompactV1) >= 0)
        return "MAGDA_COMPACT_V1";
    if (findRelevantStartLine(lines, WebCopilotInputFormat::JsonV1) >= 0)
        return "MAGDA_IMPORT_JSON_V1";
    if (findRelevantStartLine(lines, WebCopilotInputFormat::DslV1) >= 0)
        return "MAGDA_DSL_V1";

    return "UNKNOWN";
}

ImportPreview WebCopilotImportParser::parse(const juce::String& input) const {
    ImportPreview preview;
    preview.normalizedText = normalizeInput(input);
    if (preview.normalizedText.isEmpty()) {
        preview.error = "No input text to import.";
        return preview;
    }

    preview.formatName = detectFormatName(preview.normalizedText);

    if (preview.formatName == "MAGDA_COMPACT_V1") {
        preview.format = WebCopilotInputFormat::CompactV1;
        preview.normalizedText = trimToRelevantSection(preview.normalizedText, WebCopilotInputFormat::CompactV1);
        auto body = stripHeader(preview.normalizedText, "MAGDA_COMPACT_V1");

        CompactParser parser;
        auto instructions = parser.parse(body);
        if (instructions.empty()) {
            preview.error = parser.getLastError().isNotEmpty() ? parser.getLastError()
                                                               : "Could not parse compact import.";
            return preview;
        }

        populatePreviewFromInstructions(instructions, preview);
        preview.valid = true;
        if (!preview.normalizedText.trimStart().startsWithIgnoreCase("MAGDA_COMPACT_V1"))
            preview.warnings.add("Input had no MAGDA_COMPACT_V1 header. Parsed as compact anyway.");
        return preview;
    }

    if (preview.formatName == "MAGDA_IMPORT_JSON_V1") {
        preview.format = WebCopilotInputFormat::JsonV1;
        preview.normalizedText = trimToRelevantSection(preview.normalizedText, WebCopilotInputFormat::JsonV1);

        std::vector<Instruction> instructions;
        juce::String error;
        if (!parseJsonToInstructions(preview.normalizedText, instructions, error)) {
            preview.error = error.isNotEmpty() ? error : "Could not parse JSON import.";
            return preview;
        }

        populatePreviewFromInstructions(instructions, preview);
        preview.valid = true;
        return preview;
    }

    if (preview.formatName == "MAGDA_DSL_V1") {
        preview.format = WebCopilotInputFormat::DslV1;
        preview.normalizedText = trimToRelevantSection(preview.normalizedText, WebCopilotInputFormat::DslV1);
        preview.valid = true;
        preview.actions.add("Execute raw MAGDA DSL (advanced mode)");
        preview.destructive = true;
        preview.warnings.add("DSL preview is coarse. Review carefully before applying.");
        return preview;
    }

    preview.error = "Could not detect a supported import format.";
    return preview;
}

bool WebCopilotImportParser::apply(const ImportPreview& preview, juce::String& outResults,
                                   const WebCopilotApplyOptions& options) const {
    outResults.clear();

    if (!preview.valid) {
        outResults = preview.error;
        return false;
    }

    if (preview.format == WebCopilotInputFormat::CompactV1 ||
        preview.format == WebCopilotInputFormat::JsonV1) {
        juce::StringArray logs;
        if (options.overwriteExistingClips)
            deleteOverlappingClips(preview.compactInstructions, logs);

        CompactExecutor executor;
        const bool ok = executor.execute(preview.compactInstructions);
        if (!logs.isEmpty())
            outResults = logs.joinIntoString("\n");
        auto execResults = executor.getResults();
        if (execResults.isNotEmpty())
            outResults = outResults.isNotEmpty() ? outResults + "\n" + execResults : execResults;
        if (!ok && executor.getError().isNotEmpty())
            outResults = executor.getError() + (outResults.isNotEmpty() ? "\n" + outResults : "");
        return ok;
    }

    if (preview.format == WebCopilotInputFormat::DslV1) {
        auto body = stripHeader(preview.normalizedText, "MAGDA_DSL_V1");
        dsl::Interpreter interpreter;
        const bool ok = interpreter.execute(body.toRawUTF8());
        outResults = ok ? interpreter.getResults() : interpreter.getError();
        return ok;
    }

    outResults = "Unsupported import format.";
    return false;
}

}  // namespace magda
