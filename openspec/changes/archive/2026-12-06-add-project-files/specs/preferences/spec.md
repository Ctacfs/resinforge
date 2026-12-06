## ADDED Requirements

### Requirement: Project settings
The Preferences window SHALL have a "Project" section with the crash-recovery autosave interval (1 to 30 minutes, default 2) and a switch to disable it.

#### Scenario: Disabled autosave
- **WHEN** the user disables autosave
- **THEN** no recovery copies are written and no restore is offered after a crash
