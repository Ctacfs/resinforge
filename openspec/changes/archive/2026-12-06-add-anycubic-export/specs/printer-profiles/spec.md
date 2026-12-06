## MODIFIED Requirements

### Requirement: Built-in and user profiles
The application SHALL ship built-in printer profiles, starting with the Anycubic Photon Mono 4K (3840 × 2400 px, 134.4 × 84 mm, 165 mm build height, mirror X, `.pwma` output). Built-in profiles SHALL be read-only; the user SHALL be able to duplicate one into a user profile. User profiles SHALL be stored as one human-readable JSON file per profile, with a format version, in the user's data directory (Linux: `~/.local/share/ResinForge/profiles/printers/`). Unknown keys in a profile file SHALL be preserved when the profile is saved again. A file that cannot be read SHALL be skipped with a warning and SHALL not prevent the others from loading. Application updates SHALL never modify user profiles.

#### Scenario: Customize a built-in profile
- **WHEN** the user duplicates the built-in Mono 4K profile, renames it and changes the build height
- **THEN** a new user profile file exists and the built-in profile is unchanged

#### Scenario: Broken profile file
- **WHEN** one profile file in the directory contains invalid JSON
- **THEN** the other profiles are listed, and a warning names the broken file
