#include <catch2/catch_matchers_string.hpp>
#include <catch2/catch_test_macros.hpp>

#include "magda/daw/project/import/WebCopilotImportParser.hpp"

using namespace magda;

TEST_CASE("WebCopilotImportParser finds later compact block inside mixed ChatGPT output",
          "[webcopilot][parser]") {
    WebCopilotImportParser parser;

    const juce::String input = R"TEXT(Here is the plan.

```markdown
I will keep drums unchanged.
```

```text
MAGDA_COMPACT_V1
TRACK "Melody"
CLIP @Melody BAR 17 LEN 8
NOTE A4 BEAT 0 LEN 1
NOTE C5 BEAT 1 LEN 1
```
)TEXT";

    auto preview = parser.parse(input);
    REQUIRE(preview.format == WebCopilotInputFormat::CompactV1);
    REQUIRE(preview.valid);
    REQUIRE(preview.compactInstructions.size() == 4);
    REQUIRE(preview.actions.size() >= 3);
    REQUIRE(preview.trackCreates == 1);
    REQUIRE(preview.clipCreates == 1);
    REQUIRE(preview.noteAdds == 2);
}

TEST_CASE("WebCopilotImportParser parses later JSON block into executable instructions",
          "[webcopilot][parser]") {
    WebCopilotImportParser parser;

    const juce::String input = R"TEXT(Quick analysis first.

```text
Not executable.
```

```json
{
  "format": "MAGDA_IMPORT_JSON_V1",
  "target_track": "Melody",
  "create_track": true,
  "clip": { "bar": 17, "length_bars": 8 },
  "notes": [
    { "pitch": "A4", "beat": 0, "length": 1 },
    { "pitch": "C5", "beat": 1, "length": 1 }
  ]
}
```
)TEXT";

    auto preview = parser.parse(input);
    REQUIRE(preview.format == WebCopilotInputFormat::JsonV1);
    REQUIRE(preview.valid);
    REQUIRE(preview.compactInstructions.size() == 4);
    REQUIRE(preview.trackCreates == 1);
    REQUIRE(preview.clipCreates == 1);
    REQUIRE(preview.noteAdds == 2);
    REQUIRE(preview.targetTracks.contains("Melody"));
    REQUIRE(preview.error.isEmpty());
}

TEST_CASE("WebCopilotImportParser accepts tracks array JSON bundles",
          "[webcopilot][parser]") {
    WebCopilotImportParser parser;

    const juce::String input = R"JSON({
  "format": "MAGDA_IMPORT_JSON_V1",
  "tracks": [
    {
      "name": "Chords",
      "create_track": true,
      "clips": [
        {
          "bar": 9,
          "length_bars": 4,
          "chords": [
            { "root": "D4", "quality": "min7", "beat": 0, "length": 4 },
            { "root": "Bb3", "quality": "maj7", "beat": 4, "length": 4 }
          ]
        }
      ]
    }
  ]
})JSON";

    auto preview = parser.parse(input);
    REQUIRE(preview.format == WebCopilotInputFormat::JsonV1);
    REQUIRE(preview.valid);
    REQUIRE(preview.trackCreates == 1);
    REQUIRE(preview.clipCreates == 1);
    REQUIRE(preview.chordAdds == 2);
    REQUIRE(preview.targetTracks.contains("Chords"));
}

TEST_CASE("WebCopilotImportParser detects later DSL fenced block",
          "[webcopilot][parser]") {
    WebCopilotImportParser parser;

    const juce::String input = R"TEXT(Some explanation here.

```text
This fenced block is just notes.
```

```dsl
MAGDA_DSL_V1
track(name="Melody", new=true).clip.new(bar=17, length_bars=8)
```
)TEXT";

    auto preview = parser.parse(input);
    REQUIRE(preview.format == WebCopilotInputFormat::DslV1);
    REQUIRE(preview.valid);
    REQUIRE(preview.destructive);
    REQUIRE_THAT(preview.actions.joinIntoString("\n").toStdString(),
                 Catch::Matchers::ContainsSubstring("Execute raw MAGDA DSL"));
}
