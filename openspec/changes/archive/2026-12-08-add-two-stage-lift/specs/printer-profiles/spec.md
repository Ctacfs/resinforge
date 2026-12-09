## MODIFIED Requirements

### Requirement: Printer profile contents
A printer profile SHALL describe the machine: a name, an optional vendor, model and notes, the screen resolution in pixels (X × Y), the screen size in millimeters (width × depth), the maximum build height, mirroring of the output image along X and Y, the image orientation (landscape or portrait), the output file format and the resin options the machine does not support, each with the resin option the machine uses instead or none (none listed when missing in a file). Everything about how the printer runs a resin — blocked options and changed behaviour — SHALL be described in the printer profile. The built-in Photon Mono 4K SHALL list: bottom light-off delay → light-off delay of the normal layers (its format has one wait for all layers); retract height 2 of the bottom and of the normal layers → the first lift height of that group (its format has no retract distances; the platform comes back the way it went up). The pixel size SHALL be derived from the screen size and resolution and shown with the profile. The printable plate area SHALL be the screen area, centered on the plate. Values SHALL be validated: resolution 1–32768 px per axis, screen size 1–1000 mm per axis, build height 1–1000 mm, a non-empty name; an invalid profile SHALL not be saved and the user SHALL see which field is invalid.

#### Scenario: Derived pixel size
- **WHEN** a profile has a 3840 × 2400 px screen of 134.4 × 84 mm
- **THEN** the pixel size is shown as 35 × 35 µm

#### Scenario: Invalid value
- **WHEN** the user enters a resolution of 0 and tries to save
- **THEN** the profile is not saved and the resolution field is marked with the reason

#### Scenario: Retract mirrors the lift on the Mono 4K
- **WHEN** a resin lifts the normal layers 10 mm slowly and 10 mm fast and sets retract height 2 to 5 mm, and the
  printer is the built-in Photon Mono 4K
- **THEN** retract height 2 is shown disabled and the estimate counts 10 mm fast and 10 mm slow when coming back

### Requirement: Printer manager
"Manage printers…" SHALL open a non-modal window listing all profiles, with New, Duplicate and Delete, and the selected profile's fields, including a checklist of unsupported resin options, each ticked option with a choice of what the printer uses instead (another resin option or nothing, pre-filled with the usual counterpart) (a profile is renamed by editing its name). Built-in profiles SHALL be shown read-only, with Duplicate available. Edits to a user profile SHALL be kept in the window until the user chooses Save (validates and writes the file) or Revert; closing the window with unsaved edits SHALL ask whether to save, discard or keep editing. Deleting a profile SHALL ask for confirmation; deleting the current profile SHALL switch to the built-in default. User profile names SHALL be unique.

#### Scenario: Edit and save
- **WHEN** the user changes the screen size of the current user profile and clicks Save
- **THEN** the file is written and the plate in the viewport takes the new size

#### Scenario: Unsaved edits on close
- **WHEN** the user closes the manager with unsaved edits
- **THEN** a dialog offers Save, Discard and Cancel

#### Scenario: Duplicate name
- **WHEN** the user renames a profile to the name of another user profile
- **THEN** the rename is refused with a message

#### Scenario: Unsupported option
- **WHEN** the user ticks "Bottom light-off delay" under unsupported resin options of a user profile and saves
- **THEN** with this printer current, the Slice panel shows that field disabled
