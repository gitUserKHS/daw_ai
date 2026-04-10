#include "PromptTemplateGenerator.hpp"

namespace magda {
namespace {

juce::String buildCompactOnlyFooter() {
    return R"PROMPT(
Output requirements:
- Output only MAGDA_COMPACT_V1
- Do not add commentary, markdown fences, headings, or explanations
- Use explicit track targets such as @TrackName whenever possible
- Create clips before NOTE / CHORD / ARP events if needed
)PROMPT";
}

juce::String buildJsonOnlyFooter() {
    return R"PROMPT(
Output requirements:
- Output only MAGDA_IMPORT_JSON_V1 JSON
- Do not add commentary, markdown fences, headings, or explanations
- Keep the JSON compact but valid
- Prefer explicit target_track or tracks[].name fields
)PROMPT";
}

}  // namespace

juce::StringArray PromptTemplateGenerator::getTemplateNames() {
    return {"Analyze Arrangement",      "Continue Chords",         "Generate Melody",
            "Rewrite Bassline",         "Generate Drum Variation",  "Build Next Section",
            "Suggest Variation",        "Arrangement Gap Analysis", "Convert to MAGDA_COMPACT_V1",
            "Convert to MAGDA_IMPORT_JSON_V1"};
}

juce::String PromptTemplateGenerator::createPrompt(const juce::String& templateName,
                                                   const juce::String& briefText) {
    juce::String lower = templateName.toLowerCase();
    juce::String prompt;

    if (lower.contains("analyze arrangement")) {
        prompt = R"PROMPT(You are helping with a MAGDA DAW project.

Read the project brief and give a concise arrangement / composition analysis.
Focus on:
- missing roles or weak sections
- repetition vs. variation
- tension / release across the timeline
- section-to-section transitions
- concrete next actions that are realistic for this project state

Do not output DSL, JSON, or MAGDA_COMPACT_V1 unless explicitly asked.
)PROMPT";
    } else if (lower.contains("arrangement gap")) {
        prompt = R"PROMPT(You are helping with a MAGDA DAW project.

Read the project brief and identify the biggest arrangement gaps.
Focus on empty ranges, low-energy transitions, underused roles, and places where a contrasting layer would help.
Give practical suggestions in plain prose only.
)PROMPT";
    } else if (lower.contains("continue chords")) {
        prompt = R"PROMPT(You are helping with a MAGDA DAW project.

Read the brief and continue the harmonic idea.
Target the most likely harmonic or chord track from the brief.
Keep genre, key, and mood consistent while increasing forward motion.
)PROMPT" + buildCompactOnlyFooter();
    } else if (lower.contains("generate melody")) {
        prompt = R"PROMPT(You are helping with a MAGDA DAW project.

Read the brief and generate a simple, singable melody that fits the current harmony.
Prefer clear phrasing, repeated motifs, and realistic note density.
Avoid overcrowding busy drum or bass material.
)PROMPT" + buildCompactOnlyFooter();
    } else if (lower.contains("rewrite bassline") || lower.contains("generate bassline")) {
        prompt = R"PROMPT(You are helping with a MAGDA DAW project.

Read the brief and write or rewrite a supportive bassline.
Respect the groove, leave room for the drums, and follow the harmonic rhythm.
Keep the line playable and stylistically believable.
)PROMPT" + buildCompactOnlyFooter();
    } else if (lower.contains("drum variation")) {
        prompt = R"PROMPT(You are helping with a MAGDA DAW project.

Read the brief and create a drum variation for the most likely drums track.
Keep the groove recognizable but introduce tasteful variation through accent changes, fills, or note density changes.
Do not replace the entire rhythm unless the brief asks for it.
)PROMPT" + buildCompactOnlyFooter();
    } else if (lower.contains("build next section")) {
        prompt = R"PROMPT(You are helping with a MAGDA DAW project.

Read the brief and build the next musical section.
Use the current context to decide whether the next section should add tension, release, contrast, or simplification.
Generate only the minimum material needed for a convincing next section.
)PROMPT" + buildCompactOnlyFooter();
    } else if (lower.contains("suggest variation")) {
        prompt = R"PROMPT(You are helping with a MAGDA DAW project.

Read the brief and suggest one tasteful variation for the selected material.
First write one short paragraph explaining the idea and why it helps.
Then, if a concrete edit makes sense, provide a second block in MAGDA_COMPACT_V1 with no extra commentary around it.
)PROMPT";
    } else if (lower.contains("import_json") || lower.contains("json")) {
        prompt = R"PROMPT(You are helping with a MAGDA DAW project.

Convert the user's intended musical change into structured JSON that MAGDA can import.
Prefer target_track, clip, notes, chords, arps, fx, and props fields.
If multiple tracks are needed, use a top-level tracks array.
)PROMPT" + buildJsonOnlyFooter();
    } else {
        prompt = R"PROMPT(You are helping with a MAGDA DAW project.

Convert the user's intended musical change into MAGDA_COMPACT_V1.
Prefer explicit track references and simple, human-readable instructions.
)PROMPT" + buildCompactOnlyFooter();
    }

    if (briefText.isNotEmpty())
        prompt << "\nProject brief:\n" << briefText.trim() << "\n";

    return prompt.trim();
}

}  // namespace magda
