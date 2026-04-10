#include <catch2/catch_matchers_string.hpp>
#include <catch2/catch_test_macros.hpp>

#include "magda/daw/project/export/DrumPatternWebBridge.hpp"

using namespace magda;

TEST_CASE("DrumPatternWebBridge parses later fenced drum JSON", "[drum-web][parser]") {
    const juce::String input = R"TEXT(A nice beat idea.

```markdown
Keep the snare simple.
```

```json
{
  "format": "MAGDA_DRUM_PATTERN_V1",
  "description": "Club beat",
  "mode": "replace",
  "step_resolution": 0.25,
  "pads": [
    {"name": "Kick", "note": 36, "hits": [0, 4, 8, 12], "velocity": 112},
    {"name": "Snare", "note": 38, "hits": [4, 12], "velocity": 98},
    {"name": "Hat", "note": 42, "hits": [0, 2, 4, 6, 8, 10, 12, 14], "velocity": 80}
  ]
}
```
)TEXT";

    std::vector<DrumPadDescriptor> pads = {{36, "Kick"}, {38, "Snare"}, {42, "Hat"}};
    auto result = DrumPatternWebBridge::parsePatternResponse(input, pads);
    REQUIRE(result.success);
    REQUIRE(result.description == "Club beat");
    REQUIRE(result.notes.size() == 14);
    REQUIRE(result.notes[0].noteNumber == 36);
    REQUIRE(result.notes[0].startBeat == Catch::Approx(0.0));
    REQUIRE(result.notes[1].startBeat == Catch::Approx(1.0));
}

TEST_CASE("DrumPatternWebBridge resolves pad names and append mode", "[drum-web][parser]") {
    const juce::String input = R"JSON({
  "description": "Hat lift",
  "mode": "append",
  "step_resolution": 0.25,
  "pads": [
    {"name": "ClosedHat", "hits": [{"step": 1, "velocity": 76}, {"step": 3, "velocity": 82}]},
    {"name": "Kick", "hits": [{"beat": 3.5, "velocity": 110, "length_beats": 0.5}]}
  ]
})JSON";

    std::vector<DrumPadDescriptor> pads = {{36, "Kick"}, {42, "ClosedHat"}};
    auto result = DrumPatternWebBridge::parsePatternResponse(input, pads);
    REQUIRE(result.success);
    REQUIRE_FALSE(result.replaceExisting);
    REQUIRE(result.notes.size() == 3);
    REQUIRE(result.notes[0].noteNumber == 42);
    REQUIRE(result.notes[0].startBeat == Catch::Approx(0.25));
    REQUIRE(result.notes[2].noteNumber == 36);
    REQUIRE(result.notes[2].lengthBeats == Catch::Approx(0.5));
    REQUIRE_THAT(result.warnings.joinIntoString("\n").toStdString(),
                 Catch::Matchers::ContainsSubstring("omitted format"));
}
