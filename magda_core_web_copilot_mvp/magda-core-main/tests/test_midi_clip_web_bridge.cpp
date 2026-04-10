#include <catch2/catch_matchers_string.hpp>
#include <catch2/catch_test_macros.hpp>

#include "magda/daw/project/export/MidiClipWebBridge.hpp"

using namespace magda;

TEST_CASE("MidiClipWebBridge parses later fenced MIDI clip JSON", "[midi-web][parser]") {
    const juce::String input = R"TEXT(Here's a clip idea.

```markdown
Keep the shape narrow.
```

```json
{
  "format": "MAGDA_MIDI_CLIP_V1",
  "description": "Hook variation",
  "mode": "replace",
  "notes": [
    {"note": 60, "beat": 0, "len": 1, "velocity": 100},
    {"note": "E4", "beat": 1.5, "len": 0.5, "velocity": 92},
    {"note": 67, "beat": 2, "len": 1, "velocity": 108}
  ],
  "chords": [
    {"symbol": "Cmaj7", "beat": 0, "len": 4}
  ]
}
```
)TEXT";

    auto result = MidiClipWebBridge::parseClipResponse(input);
    REQUIRE(result.success);
    REQUIRE(result.description == "Hook variation");
    REQUIRE(result.replaceExisting);
    REQUIRE(result.notes.size() == 3);
    REQUIRE(result.notes[1].noteNumber == 64);
    REQUIRE(result.notes[1].startBeat == Catch::Approx(1.5));
    REQUIRE(result.chordAnnotations.size() == 1);
    REQUIRE(result.chordAnnotations[0].chordName == "Cmaj7");
}

TEST_CASE("MidiClipWebBridge accepts append mode without explicit format", "[midi-web][parser]") {
    const juce::String input = R"JSON({
  "description": "Counter line",
  "mode": "append",
  "notes": [
    {"pitch": "A3", "start": 0.5, "length": 0.5, "vel": 88},
    {"pitch": "C4", "start": 1.5, "length": 0.5, "vel": 84}
  ]
})JSON";

    auto result = MidiClipWebBridge::parseClipResponse(input);
    REQUIRE(result.success);
    REQUIRE_FALSE(result.replaceExisting);
    REQUIRE(result.notes.size() == 2);
    REQUIRE(result.notes[0].noteNumber == 57);
    REQUIRE(result.notes[0].velocity == 88);
    REQUIRE_THAT(result.warnings.joinIntoString("\n").toStdString(),
                 Catch::Matchers::ContainsSubstring("omitted format"));
}
