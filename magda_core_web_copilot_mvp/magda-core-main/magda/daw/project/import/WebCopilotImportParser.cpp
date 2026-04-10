#include "WebCopilotImportParser.hpp"

#include <algorithm>

namespace magda {
namespace {

juce::String uppercase(const juce::String& text) {
    return text.trim().toUpperCase();
}

juce::String normaliseTrackName(const juce::String& token) {
    auto result = token.trim();
    if (result.startsWithChar('@'))
        result = result.fromFirstOccurrenceOf("@", false, false).substring(1).trim();
    return result.trim();
}

bool tryParseNamedDouble(const std::vector<juce::String>& tokens, const juce::String& key,
                         double& outValue) {
    auto upperKey = key.toUpperCase();
    for (size_t i = 0; i + 1 < tokens.size(); ++i) {
        if (tokens[i].trim().toUpperCase() == upperKey) {
            outValue = tokens[i + 1].getDoubleValue();
            return true;
        }
    }
    return false;
}

bool tryParseNamedInt(const std::vector<juce::String>& tokens, const juce::String& key,
                      int& outValue) {
    auto upperKey = key.toUpperCase();
    for (size_t i = 0; i + 1 < tokens.size(); ++i) {
        if (tokens[i].trim().toUpperCase() == upperKey) {
            outValue = tokens[i + 1].getIntValue();
            return true;
        }
    }
    return false;
}

juce::String collectRemaining(const std::vector<juce::String>& tokens, size_t startIndex) {
    juce::StringArray parts;
    for (size_t i = startIndex; i < tokens.size(); ++i)
        parts.add(tokens[i]);
    return parts.joinIntoString(" ").trim();
}

TrackRef parseExplicitTrackRef(const std::vector<juce::String>& tokens, size_t& index) {
    TrackRef ref;

    if (index >= tokens.size())
        return ref;

    auto token = tokens[index].trim();
    if (token.equalsIgnoreCase("TRACK")) {
        if (index + 1 < tokens.size()) {
            ref.name = tokens[index + 1].trim();
            index += 2;
            return ref;
        }
    }

    if (token == "@" && index + 1 < tokens.size()) {
        ref.name = tokens[index + 1].trim();
        index += 2;
        return ref;
    }

    if (token.startsWithChar('@')) {
        ref.name = normaliseTrackName(token);
        index += 1;
        return ref;
    }

    return ref;
}

bool isDslLikely(const juce::String& text) {
    auto trimmed = text.trim();
    return trimmed.contains("track(") || trimmed.contains("clip.new") || trimmed.contains(".fx.") ||
           trimmed.startsWith("MAGDA_DSL_V1");
}

bool startsWithDslPayload(const juce::String& text) {
    auto trimmed = text.trimStart();
    return trimmed.startsWithIgnoreCase("MAGDA_DSL_V1") || trimmed.startsWithIgnoreCase("track(") ||
           trimmed.startsWithIgnoreCase("clip.new") || trimmed.startsWithIgnoreCase("select(");
}

bool startsWithStructuredPayload(const juce::String& text) {
    auto trimmed = text.trim();
    return trimmed.startsWithIgnoreCase("MAGDA_COMPACT_V1") ||
           trimmed.startsWithIgnoreCase("MAGDA_IMPORT_JSON_V1") ||
           trimmed.startsWithIgnoreCase("MAGDA_JSON_IMPORT_V1") || trimmed.startsWithChar('{') ||
           startsWithDslPayload(trimmed);
}

int indexOfIgnoreCase(const juce::String& haystack, const juce::String& needle) {
    return haystack.toUpperCase().indexOf(needle.toUpperCase());
}

juce::String extractStructuredSuffix(const juce::String& text) {
    auto trimmed = text.trim();
    if (trimmed.isEmpty())
        return {};

    if (startsWithStructuredPayload(trimmed))
        return trimmed;

    auto uppercaseText = trimmed.toUpperCase();
    auto braceIndex = trimmed.indexOfChar('{');
    if (braceIndex >= 0 &&
        (uppercaseText.contains("\"FORMAT\"") || uppercaseText.contains("\"INSTRUCTIONS\"") ||
         uppercaseText.contains("\"NOTES\"") || uppercaseText.contains("\"CHORDS\"") ||
         uppercaseText.contains("\"CLIP\""))) {
        return trimmed.substring(braceIndex).trim();
    }

    const juce::StringArray explicitMarkers{"MAGDA_COMPACT_V1", "MAGDA_IMPORT_JSON_V1",
                                            "MAGDA_JSON_IMPORT_V1", "MAGDA_DSL_V1"};
    int bestExplicitIndex = -1;
    for (const auto& marker : explicitMarkers) {
        auto markerIndex = indexOfIgnoreCase(trimmed, marker);
        if (markerIndex >= 0 && (bestExplicitIndex < 0 || markerIndex < bestExplicitIndex))
            bestExplicitIndex = markerIndex;
    }
    if (bestExplicitIndex >= 0)
        return trimmed.substring(bestExplicitIndex).trim();

    const juce::StringArray dslMarkers{"track(", "clip.new", "select("};
    int bestDslIndex = -1;
    for (const auto& marker : dslMarkers) {
        auto markerIndex = indexOfIgnoreCase(trimmed, marker);
        if (markerIndex >= 0 && (bestDslIndex < 0 || markerIndex < bestDslIndex))
            bestDslIndex = markerIndex;
    }
    if (bestDslIndex >= 0)
        return trimmed.substring(bestDslIndex).trim();

    return trimmed;
}

juce::String formatTrackRef(const TrackRef& ref) {
    if (ref.implicit)
        return "current track";
    if (ref.id > 0)
        return "track #" + juce::String(ref.id);
    if (ref.name.isNotEmpty())
        return "track '" + ref.name + "'";
    return "current track";
}

}  // namespace

juce::String WebCopilotImportParser::formatName(WebCopilotFormat format) {
    switch (format) {
        case WebCopilotFormat::Unknown:
            return "Unknown";
        case WebCopilotFormat::MagdaCompactV1:
            return "MAGDA_COMPACT_V1";
        case WebCopilotFormat::MagdaImportJsonV1:
            return "MAGDA_IMPORT_JSON_V1";
        case WebCopilotFormat::MagdaDslV1:
            return "MAGDA_DSL_V1";
        case WebCopilotFormat::LegacyCompact:
            return "Legacy compact";
    }
    return "Unknown";
}

juce::String WebCopilotImportParser::stripCodeFence(const juce::String& rawText) {
    auto text = rawText.trim();
    if (!text.contains("```"))
        return extractStructuredSuffix(text);

    juce::String fallbackBlock;
    int searchStart = 0;
    while (searchStart < text.length()) {
        auto openFence = text.indexOf(searchStart, "```");
        if (openFence < 0)
            break;

        auto headerEnd = text.indexOfChar(openFence + 3, '\n');
        if (headerEnd < 0)
            break;

        auto fenceInfo = text.substring(openFence + 3, headerEnd).trim();
        auto closeFence = text.indexOf(headerEnd + 1, "```");

        juce::String blockBody;
        if (closeFence >= 0)
            blockBody = text.substring(headerEnd + 1, closeFence).trim();
        else
            blockBody = text.substring(headerEnd + 1).trim();

        auto candidate = fenceInfo.isNotEmpty() ? fenceInfo + "\n" + blockBody : blockBody;
        auto extracted = extractStructuredSuffix(candidate);
        if (fallbackBlock.isEmpty())
            fallbackBlock = extracted;
        if (startsWithStructuredPayload(extracted))
            return extracted;

        if (closeFence < 0)
            break;
        searchStart = closeFence + 3;
    }

    if (fallbackBlock.isNotEmpty())
        return fallbackBlock;

    return extractStructuredSuffix(text);
}

std::vector<juce::String> WebCopilotImportParser::tokenizePreservingQuotes(const juce::String& line) {
    std::vector<juce::String> tokens;
    juce::String current;
    bool inQuote = false;

    for (int i = 0; i < line.length(); ++i) {
        auto ch = line[i];
        if (ch == '"') {
            inQuote = !inQuote;
            continue;
        }

        if (!inQuote && juce::CharacterFunctions::isWhitespace(ch)) {
            if (current.isNotEmpty()) {
                tokens.push_back(current.trim());
                current.clear();
            }
            continue;
        }

        current << ch;
    }

    if (current.isNotEmpty())
        tokens.push_back(current.trim());

    return tokens;
}

juce::String WebCopilotImportParser::trimQuotes(const juce::String& value) {
    auto trimmed = value.trim();
    if (trimmed.length() >= 2 && trimmed.startsWithChar('"') && trimmed.endsWithChar('"'))
        return trimmed.substring(1, trimmed.length() - 1);
    return trimmed;
}

bool WebCopilotImportParser::isNumeric(const juce::String& value) {
    auto trimmed = value.trim();
    if (trimmed.isEmpty())
        return false;
    bool decimalSeen = false;
    for (int i = 0; i < trimmed.length(); ++i) {
        auto ch = trimmed[i];
        if (i == 0 && (ch == '-' || ch == '+'))
            continue;
        if (ch == '.') {
            if (decimalSeen)
                return false;
            decimalSeen = true;
            continue;
        }
        if (!juce::CharacterFunctions::isDigit(ch))
            return false;
    }
    return true;
}

TrackRef WebCopilotImportParser::parseTrackRefToken(const juce::String& token) {
    TrackRef ref;
    auto trimmed = token.trim();
    if (trimmed.isEmpty()) {
        ref.implicit = true;
        return ref;
    }
    if (trimmed.startsWithChar('@')) {
        ref.name = normaliseTrackName(trimmed);
        return ref;
    }
    if (isNumeric(trimmed)) {
        ref.id = trimmed.getIntValue();
        return ref;
    }
    ref.name = trimmed;
    return ref;
}

void WebCopilotImportParser::addPreviewLine(ImportPreview& preview, const juce::String& line) {
    if (line.isNotEmpty())
        preview.summaryLines.add(line);
}

void WebCopilotImportParser::summariseInstructions(ImportPreview& preview) {
    for (const auto& instruction : preview.instructions) {
        switch (instruction.opcode) {
            case OpCode::Track: {
                preview.trackCreates++;
                const auto& op = std::get<TrackOp>(instruction.payload);
                if (op.fxAlias.isNotEmpty())
                    addPreviewLine(preview, "+ Create track from FX alias '" + op.fxAlias + "'");
                else
                    addPreviewLine(preview, "+ Create track '" + op.name + "'");
                break;
            }
            case OpCode::Clip: {
                preview.clipCreates++;
                const auto& op = std::get<ClipOp>(instruction.payload);
                addPreviewLine(preview, "+ Create clip on " + formatTrackRef(op.target) +
                                            " at bar " + juce::String(op.bar, 2) +
                                            " for " + juce::String(op.lengthBars, 2) + " bars");
                break;
            }
            case OpCode::Note: {
                preview.noteAdds++;
                const auto& op = std::get<NoteOp>(instruction.payload);
                addPreviewLine(preview, "+ Add note " + op.pitch + " at beat " +
                                            juce::String(op.beat, 2) + " len " +
                                            juce::String(op.length, 2));
                break;
            }
            case OpCode::Chord: {
                preview.chordAdds++;
                const auto& op = std::get<ChordOp>(instruction.payload);
                addPreviewLine(preview, "+ Add chord " + op.root + " " + op.quality +
                                            " at beat " + juce::String(op.beat, 2));
                break;
            }
            case OpCode::Fx: {
                preview.fxAdds++;
                const auto& op = std::get<FxOp>(instruction.payload);
                addPreviewLine(preview, "+ Add FX '" + op.fxName + "' on " +
                                            formatTrackRef(op.target));
                break;
            }
            case OpCode::Set: {
                const auto& op = std::get<SetOp>(instruction.payload);
                juce::StringArray pairs;
                for (const auto& key : op.props.getAllKeys())
                    pairs.add(key + "=" + op.props.getValue(key, {}));
                addPreviewLine(preview, "~ Set " + formatTrackRef(op.target) + ": " +
                                            pairs.joinIntoString(", "));
                break;
            }
            case OpCode::Mute: {
                const auto& op = std::get<MuteOp>(instruction.payload);
                addPreviewLine(preview, "~ Mute track '" + op.name + "'");
                break;
            }
            case OpCode::Solo: {
                const auto& op = std::get<SoloOp>(instruction.payload);
                addPreviewLine(preview, "~ Solo track '" + op.name + "'");
                break;
            }
            case OpCode::Del: {
                preview.destructive = true;
                const auto& op = std::get<DelOp>(instruction.payload);
                addPreviewLine(preview, "! Delete " + formatTrackRef(op.target));
                break;
            }
            case OpCode::Arp: {
                const auto& op = std::get<ArpOp>(instruction.payload);
                addPreviewLine(preview, "+ Add arp " + op.root + " " + op.quality + " at beat " +
                                            juce::String(op.beat, 2));
                break;
            }
            case OpCode::Select: {
                addPreviewLine(preview, "~ Selection command");
                break;
            }
        }
    }

    if (preview.instructions.empty() && preview.rawDsl.isEmpty())
        preview.warning = "No executable instructions were detected.";
}

ImportPreview WebCopilotImportParser::parse(const juce::String& rawText) const {
    auto text = stripCodeFence(rawText).trim();
    if (text.isEmpty()) {
        ImportPreview preview;
        preview.error = "Paste AI output first.";
        return preview;
    }

    if (text.startsWithIgnoreCase("MAGDA_COMPACT_V1"))
        return parseCompactV1(text);

    if (text.startsWithChar('{'))
        return parseImportJsonV1(text);

    if (isDslLikely(text))
        return parseDslV1(text);

    return parseLegacyCompact(text);
}

ImportPreview WebCopilotImportParser::parseCompactV1(const juce::String& text) const {
    ImportPreview preview;
    preview.format = WebCopilotFormat::MagdaCompactV1;
    preview.detectedFormatName = formatName(preview.format);

    juce::StringArray lines;
    lines.addLines(text);

    int lineNumber = 0;
    for (auto rawLine : lines) {
        lineNumber++;
        auto line = rawLine.trim();
        if (line.isEmpty() || line.startsWith("//") || line.startsWithChar('#'))
            continue;
        if (uppercase(line) == "MAGDA_COMPACT_V1")
            continue;

        auto tokens = tokenizePreservingQuotes(line);
        if (tokens.empty())
            continue;

        auto op = uppercase(tokens[0]);

        if (op == "TRACK") {
            TrackOp payload;
            if (tokens.size() >= 3 && uppercase(tokens[1]) == "FX") {
                payload.fxAlias = collectRemaining(tokens, 2);
            } else {
                payload.name = collectRemaining(tokens, 1);
            }
            if (payload.name.isEmpty() && payload.fxAlias.isEmpty()) {
                preview.error = "TRACK line " + juce::String(lineNumber) + " is missing a name.";
                return preview;
            }
            preview.instructions.push_back({OpCode::Track, payload});
            continue;
        }

        if (op == "CLIP") {
            ClipOp payload;
            payload.target.implicit = true;
            size_t index = 1;
            auto explicitRef = parseExplicitTrackRef(tokens, index);
            if (explicitRef.id > 0 || explicitRef.name.isNotEmpty())
                payload.target = explicitRef;
            double bar = 0.0;
            double len = 0.0;
            if (!tryParseNamedDouble(tokens, "BAR", bar) || !tryParseNamedDouble(tokens, "LEN", len)) {
                preview.error = "CLIP line " + juce::String(lineNumber) + " must include BAR and LEN.";
                return preview;
            }
            payload.bar = bar;
            payload.lengthBars = len;
            for (size_t i = 0; i + 1 < tokens.size(); ++i) {
                if (uppercase(tokens[i]) == "NAME") {
                    payload.name = tokens[i + 1];
                    break;
                }
            }
            preview.instructions.push_back({OpCode::Clip, payload});
            continue;
        }

        if (op == "CHORD") {
            if (tokens.size() < 3) {
                preview.error = "CHORD line " + juce::String(lineNumber) + " must include root and quality.";
                return preview;
            }
            ChordOp payload;
            payload.root = tokens[1];
            payload.quality = tokens[2];
            if (!tryParseNamedDouble(tokens, "BEAT", payload.beat) ||
                !tryParseNamedDouble(tokens, "LEN", payload.length)) {
                preview.error = "CHORD line " + juce::String(lineNumber) + " must include BEAT and LEN.";
                return preview;
            }
            tryParseNamedInt(tokens, "VEL", payload.velocity);
            preview.instructions.push_back({OpCode::Chord, payload});
            continue;
        }

        if (op == "NOTE") {
            if (tokens.size() < 2) {
                preview.error = "NOTE line " + juce::String(lineNumber) + " must include a pitch.";
                return preview;
            }
            NoteOp payload;
            payload.pitch = tokens[1];
            if (!tryParseNamedDouble(tokens, "BEAT", payload.beat) ||
                !tryParseNamedDouble(tokens, "LEN", payload.length)) {
                preview.error = "NOTE line " + juce::String(lineNumber) + " must include BEAT and LEN.";
                return preview;
            }
            tryParseNamedInt(tokens, "VEL", payload.velocity);
            preview.instructions.push_back({OpCode::Note, payload});
            continue;
        }

        if (op == "ARP") {
            if (tokens.size() < 3) {
                preview.error = "ARP line " + juce::String(lineNumber) + " must include root and quality.";
                return preview;
            }
            ArpOp payload;
            payload.root = tokens[1];
            payload.quality = tokens[2];
            if (!tryParseNamedDouble(tokens, "BEAT", payload.beat) ||
                !tryParseNamedDouble(tokens, "STEP", payload.step)) {
                preview.error = "ARP line " + juce::String(lineNumber) + " must include BEAT and STEP.";
                return preview;
            }
            tryParseNamedDouble(tokens, "BEATS", payload.beats);
            preview.instructions.push_back({OpCode::Arp, payload});
            continue;
        }

        if (op == "FX") {
            FxOp payload;
            payload.target.implicit = true;
            size_t index = 1;
            auto explicitRef = parseExplicitTrackRef(tokens, index);
            if (explicitRef.id > 0 || explicitRef.name.isNotEmpty())
                payload.target = explicitRef;
            payload.fxName = collectRemaining(tokens, index);
            if (payload.fxName.isEmpty()) {
                preview.error = "FX line " + juce::String(lineNumber) + " is missing the effect name.";
                return preview;
            }
            preview.instructions.push_back({OpCode::Fx, payload});
            continue;
        }

        if (op == "SET") {
            SetOp payload;
            payload.target.implicit = true;
            size_t index = 1;
            auto explicitRef = parseExplicitTrackRef(tokens, index);
            if (explicitRef.id > 0 || explicitRef.name.isNotEmpty())
                payload.target = explicitRef;
            for (; index < tokens.size(); ++index) {
                auto token = tokens[index];
                auto eq = token.indexOfChar('=');
                if (eq > 0)
                    payload.props.set(token.substring(0, eq), token.substring(eq + 1));
            }
            if (payload.props.size() == 0) {
                preview.error = "SET line " + juce::String(lineNumber) + " needs key=value pairs.";
                return preview;
            }
            preview.instructions.push_back({OpCode::Set, payload});
            continue;
        }

        if (op == "DEL") {
            if (tokens.size() < 2) {
                preview.error = "DEL line " + juce::String(lineNumber) + " needs a target.";
                return preview;
            }
            DelOp payload;
            if (uppercase(tokens[1]) == "TRACK" && tokens.size() >= 3)
                payload.target = parseTrackRefToken(tokens[2]);
            else
                payload.target = parseTrackRefToken(tokens[1]);
            preview.instructions.push_back({OpCode::Del, payload});
            continue;
        }

        if (op == "MUTE") {
            MuteOp payload;
            payload.name = collectRemaining(tokens, 1);
            if (payload.name.isEmpty()) {
                preview.error = "MUTE line " + juce::String(lineNumber) + " needs a track name.";
                return preview;
            }
            preview.instructions.push_back({OpCode::Mute, payload});
            continue;
        }

        if (op == "SOLO") {
            SoloOp payload;
            payload.name = collectRemaining(tokens, 1);
            if (payload.name.isEmpty()) {
                preview.error = "SOLO line " + juce::String(lineNumber) + " needs a track name.";
                return preview;
            }
            preview.instructions.push_back({OpCode::Solo, payload});
            continue;
        }

        preview.error = "Unsupported MAGDA_COMPACT_V1 line " + juce::String(lineNumber) + ": " + line;
        return preview;
    }

    preview.valid = !preview.instructions.empty();
    if (!preview.valid)
        preview.warning = "No instructions found inside MAGDA_COMPACT_V1 block.";
    summariseInstructions(preview);
    return preview;
}

ImportPreview WebCopilotImportParser::parseImportJsonV1(const juce::String& text) const {
    ImportPreview preview;
    preview.format = WebCopilotFormat::MagdaImportJsonV1;
    preview.detectedFormatName = formatName(preview.format);

    auto parsed = juce::JSON::parse(text);
    if (parsed.isVoid() || !parsed.isObject()) {
        preview.error = "Could not parse JSON import payload.";
        return preview;
    }

    auto* obj = parsed.getDynamicObject();
    if (obj == nullptr) {
        preview.error = "Import JSON root must be an object.";
        return preview;
    }

    auto format = obj->getProperty("format").toString();
    if (format.isNotEmpty() && !format.equalsIgnoreCase("MAGDA_IMPORT_JSON_V1") &&
        !format.equalsIgnoreCase("MAGDA_JSON_IMPORT_V1")) {
        preview.warning = "JSON parsed successfully, but format header was unexpected: " + format;
    }

    auto trackName = obj->getProperty("target_track").toString();
    if (trackName.isEmpty())
        trackName = obj->getProperty("track").toString();

    auto createTrack = static_cast<bool>(obj->getProperty("create_track"));
    if (createTrack && trackName.isNotEmpty())
        preview.instructions.push_back({OpCode::Track, TrackOp{trackName, {}}});

    if (auto clipVar = obj->getProperty("clip"); clipVar.isObject()) {
        auto* clipObj = clipVar.getDynamicObject();
        ClipOp clipOp;
        clipOp.target.implicit = trackName.isEmpty();
        if (!trackName.isEmpty())
            clipOp.target.name = trackName;
        clipOp.bar = clipObj->getProperty("bar");
        clipOp.lengthBars = clipObj->getProperty("length_bars");
        clipOp.name = clipObj->getProperty("name").toString();
        preview.instructions.push_back({OpCode::Clip, clipOp});
    }

    if (auto fxVar = obj->getProperty("fx"); fxVar.isArray()) {
        if (auto* fxArr = fxVar.getArray()) {
            for (const auto& entry : *fxArr) {
                if (!entry.isObject())
                    continue;
                auto* fxObj = entry.getDynamicObject();
                FxOp fxOp;
                auto fxTrack = fxObj->getProperty("track").toString();
                if (fxTrack.isNotEmpty())
                    fxOp.target.name = fxTrack;
                else if (trackName.isNotEmpty())
                    fxOp.target.name = trackName;
                else
                    fxOp.target.implicit = true;
                fxOp.fxName = fxObj->getProperty("name").toString();
                if (fxOp.fxName.isNotEmpty())
                    preview.instructions.push_back({OpCode::Fx, fxOp});
            }
        }
    }

    if (auto setVar = obj->getProperty("set"); setVar.isObject()) {
        auto* setObj = setVar.getDynamicObject();
        SetOp setOp;
        if (trackName.isNotEmpty())
            setOp.target.name = trackName;
        else
            setOp.target.implicit = true;
        for (const auto& key : setObj->getProperties().getAllKeys())
            setOp.props.set(key, setObj->getProperty(key).toString());
        if (setOp.props.size() > 0)
            preview.instructions.push_back({OpCode::Set, setOp});
    }

    if (auto notesVar = obj->getProperty("notes"); notesVar.isArray()) {
        if (auto* notesArr = notesVar.getArray()) {
            for (const auto& entry : *notesArr) {
                if (!entry.isObject())
                    continue;
                auto* noteObj = entry.getDynamicObject();
                NoteOp noteOp;
                noteOp.pitch = noteObj->getProperty("pitch").toString();
                noteOp.beat = noteObj->getProperty("beat");
                noteOp.length = noteObj->getProperty("length");
                if (noteObj->hasProperty("velocity"))
                    noteOp.velocity = static_cast<int>(noteObj->getProperty("velocity"));
                preview.instructions.push_back({OpCode::Note, noteOp});
            }
        }
    }

    if (auto chordsVar = obj->getProperty("chords"); chordsVar.isArray()) {
        if (auto* chordsArr = chordsVar.getArray()) {
            for (const auto& entry : *chordsArr) {
                if (!entry.isObject())
                    continue;
                auto* chordObj = entry.getDynamicObject();
                ChordOp chordOp;
                chordOp.root = chordObj->getProperty("root").toString();
                chordOp.quality = chordObj->getProperty("quality").toString();
                chordOp.beat = chordObj->getProperty("beat");
                chordOp.length = chordObj->getProperty("length");
                if (chordObj->hasProperty("velocity"))
                    chordOp.velocity = static_cast<int>(chordObj->getProperty("velocity"));
                preview.instructions.push_back({OpCode::Chord, chordOp});
            }
        }
    }

    if (auto instructionsVar = obj->getProperty("instructions"); instructionsVar.isArray()) {
        if (auto* instArr = instructionsVar.getArray()) {
            for (const auto& entry : *instArr) {
                if (!entry.isObject())
                    continue;
                auto* instObj = entry.getDynamicObject();
                auto op = instObj->getProperty("op").toString().toUpperCase();
                if (op == "TRACK") {
                    TrackOp trackOp;
                    trackOp.name = instObj->getProperty("name").toString();
                    trackOp.fxAlias = instObj->getProperty("fx_alias").toString();
                    preview.instructions.push_back({OpCode::Track, trackOp});
                } else if (op == "CLIP") {
                    ClipOp clipOp;
                    auto ref = instObj->getProperty("track").toString();
                    if (ref.isNotEmpty())
                        clipOp.target = parseTrackRefToken(ref);
                    else
                        clipOp.target.implicit = true;
                    clipOp.bar = instObj->getProperty("bar");
                    clipOp.lengthBars = instObj->getProperty("length_bars");
                    clipOp.name = instObj->getProperty("name").toString();
                    preview.instructions.push_back({OpCode::Clip, clipOp});
                } else if (op == "NOTE") {
                    NoteOp noteOp;
                    noteOp.pitch = instObj->getProperty("pitch").toString();
                    noteOp.beat = instObj->getProperty("beat");
                    noteOp.length = instObj->getProperty("length");
                    if (instObj->hasProperty("velocity"))
                        noteOp.velocity = static_cast<int>(instObj->getProperty("velocity"));
                    preview.instructions.push_back({OpCode::Note, noteOp});
                } else if (op == "CHORD") {
                    ChordOp chordOp;
                    chordOp.root = instObj->getProperty("root").toString();
                    chordOp.quality = instObj->getProperty("quality").toString();
                    chordOp.beat = instObj->getProperty("beat");
                    chordOp.length = instObj->getProperty("length");
                    if (instObj->hasProperty("velocity"))
                        chordOp.velocity = static_cast<int>(instObj->getProperty("velocity"));
                    preview.instructions.push_back({OpCode::Chord, chordOp});
                }
            }
        }
    }

    preview.valid = !preview.instructions.empty();
    if (!preview.valid)
        preview.warning = "JSON parsed but no import instructions were produced.";
    summariseInstructions(preview);
    return preview;
}

ImportPreview WebCopilotImportParser::parseDslV1(const juce::String& text) const {
    ImportPreview preview;
    preview.format = WebCopilotFormat::MagdaDslV1;
    preview.detectedFormatName = formatName(preview.format);
    preview.rawDsl = text.trim();
    if (preview.rawDsl.startsWithIgnoreCase("MAGDA_DSL_V1")) {
        juce::StringArray lines;
        lines.addLines(preview.rawDsl);
        if (lines.size() > 0)
            lines.remove(0);
        preview.rawDsl = lines.joinIntoString("\n").trim();
    }
    preview.valid = preview.rawDsl.isNotEmpty();
    if (preview.valid) {
        addPreviewLine(preview, "~ Raw DSL payload detected.");
        addPreviewLine(preview, "~ Preview is heuristic only; execution will use the DSL interpreter.");
        if (preview.rawDsl.contains("delete") || preview.rawDsl.contains(".delete"))
            preview.destructive = true;
    } else {
        preview.error = "DSL payload was empty after stripping wrapper text.";
    }
    return preview;
}

ImportPreview WebCopilotImportParser::parseLegacyCompact(const juce::String& text) const {
    ImportPreview preview;
    preview.format = WebCopilotFormat::LegacyCompact;
    preview.detectedFormatName = formatName(preview.format);

    CompactParser parser;
    preview.instructions = parser.parse(text);
    if (preview.instructions.empty()) {
        preview.error = parser.getLastError().isNotEmpty() ? parser.getLastError()
                                                           : "Could not recognise the pasted payload.";
        return preview;
    }

    preview.valid = true;
    preview.warning = "Using legacy compact syntax; MAGDA_COMPACT_V1 is recommended for web prompts.";
    summariseInstructions(preview);
    return preview;
}

}  // namespace magda
