# TouchGFX Project Update Guidelines

Follow these guidelines when adding, modifying, moving, or removing features, widgets, interactions, animations, navigation, or application logic in `osuBootleg`.

## Update code and documentation together

1. Before editing, read the [project overview](docs/README.md), the [changelog](docs/CHANGELOG.md), the documentation for each affected screen, the `.touchgfx` file, and the relevant source code.
2. Check screen and widget names, Designer properties, assets, and interactions against the implementation. Maintain Designer configuration in `STM32/TouchGFX/osuBootleg.touchgfx` and application logic in `STM32/TouchGFX/gui`. After a design change, use **Generate Code** to update generated files when the tool is available.
3. Update `docs/<ScreenName>.md` for each affected screen in the same change. Match the filename to the screen name in Designer. Add a page for each new screen. Update links and record screen renames or removals in the changelog. For shared platform changes, update `docs/README.md` and the affected screen pages.
4. Add an entry at the top of `docs/CHANGELOG.md` with the date or milestone, feature, screen, relevant files, changes made, and verification results. Preserve earlier entries. If a change replaces an existing mechanism, record the migration and bring the screen page up to date.
5. Before finishing, check that documentation names, paths, and content match the project. Report what was built or run and identify any checks limited to source inspection. Finish after updating both the affected screen pages and the changelog.

## Required structure

- Each screen page has **Screen Overview**, **Shared Behavior**, and **Feature Details** sections.
- Each feature and changelog entry has **Designer** and **Source Code** subsections. Keep both when only one side changes and use a sentence to describe the status of the other side.
- Under **Designer**, record the exact widget names and types, changed properties, assets, triggers, actions, animations, and transitions that apply.
- Under **Source Code**, record the files, classes, functions, variables, and logic, including how they connect to Designer. Identify handwritten or generated code where it affects maintenance.
- Distinguish active behavior, placeholders, and proposals. Use filenames or relative links so the documentation works from the workspace.

## Document shared behavior once

Describe each shared mechanism in detail under **Shared Behavior** and list the exact widgets that use it. When duplicating an effect or adding a widget to an existing mechanism, update that list and record any widget-specific properties. Refer back to the shared section from the feature details. In the changelog, record what changed and link to the screen page for implementation details.
