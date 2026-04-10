#include <catch2/catch_test_macros.hpp>

#include "magda/daw/project/import/WebCopilotImportParser.hpp"

using namespace magda;

TEST_CASE("WebCopilotImportParser picks the executable block from mixed ChatGPT output",
          "[web-copilot][parser]") {
    WebCopilotImportParser parser;

    auto payload = juce::String(R"(The first block is analysis only.

```text
- Add lift in the pre-chorus.
- Keep drums unchanged.
```

```MAGDA_COMPACT_V1
MAGDA_COMPACT_V1
TRACK "Chords"
CLIP @Chords BAR 9 LEN 4
CHORD D4 min7 BEAT 0 LEN 4
```
)");

    auto preview = parser.parse(payload);

    REQUIRE(preview.valid);
    REQUIRE(preview.format == WebCopilotFormat::MagdaCompactV1);
    REQUIRE(preview.trackCreates == 1);
    REQUIRE(preview.clipCreates == 1);
    REQUIRE(preview.chordAdds == 1);
    REQUIRE(preview.error.isEmpty());
}

TEST_CASE("WebCopilotImportParser finds compact payload after freeform intro",
          "[web-copilot][parser]") {
    WebCopilotImportParser parser;

    auto payload = juce::String(R"(Use this executable payload only:
MAGDA_COMPACT_V1
TRACK "Bass"
CLIP @Bass BAR 1 LEN 2
NOTE C2 BEAT 0 LEN 1
)");

    auto preview = parser.parse(payload);

    REQUIRE(preview.valid);
    REQUIRE(preview.format == WebCopilotFormat::MagdaCompactV1);
    REQUIRE(preview.trackCreates == 1);
    REQUIRE(preview.clipCreates == 1);
    REQUIRE(preview.noteAdds == 1);
}

TEST_CASE("WebCopilotImportParser finds JSON payload after freeform intro",
          "[web-copilot][parser]") {
    WebCopilotImportParser parser;

    auto payload = juce::String(R"(Use this structured JSON payload:
{"format":"MAGDA_IMPORT_JSON_V1","track":"Lead","create_track":true,"clip":{"bar":1,"length_bars":4},"notes":[{"pitch":"C4","beat":0,"length":1}]}
)");

    auto preview = parser.parse(payload);

    REQUIRE(preview.valid);
    REQUIRE(preview.format == WebCopilotFormat::MagdaImportJsonV1);
    REQUIRE(preview.trackCreates == 1);
    REQUIRE(preview.clipCreates == 1);
    REQUIRE(preview.noteAdds == 1);
}
