## ADDED Requirements

### Requirement: Built-in CTB printer
The system SHALL include a built-in experimental profile for the Elegoo Mars 2 Pro: 1620 × 2560 px, 82.62 × 130.56 mm, 160 mm build height, mirrored along X, output format `ctb` with the default file version (3). It SHALL be listed under the vendor "Elegoo" in the printer list. Its unsupported options SHALL come from the CTB file version (see output-formats); the profile itself SHALL list none.

#### Scenario: Select the Mars 2 Pro
- **WHEN** the user selects "Elegoo › Mars 2 Pro" in the printer list
- **THEN** the plate becomes 82.62 × 130.56 mm, the Slice panel shows "ctb v3 · experimental" next to Export, and the second lift stage fields are greyed out
