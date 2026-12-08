## MODIFIED Requirements

### Requirement: Printer profile contents
A printer profile SHALL describe the machine: a name, an optional vendor, model and notes, the screen resolution in pixels (X × Y), the screen size in millimeters (width × depth), the maximum build height, mirroring of the output image along X and Y, the image orientation (landscape or portrait), the output file format and the list of resin options the machine does not support (resin field keys; none when missing in a file; the built-in Photon Mono 4K lists the bottom light-off delay, since its format has one light-off delay for all layers). The pixel size SHALL be derived from the screen size and resolution and shown with the profile. The printable plate area SHALL be the screen area, centered on the plate. Values SHALL be validated: resolution 1–32768 px per axis, screen size 1–1000 mm per axis, build height 1–1000 mm, a non-empty name; an invalid profile SHALL not be saved and the user SHALL see which field is invalid.

#### Scenario: Derived pixel size
- **WHEN** a profile has a 3840 × 2400 px screen of 134.4 × 84 mm
- **THEN** the pixel size is shown as 35 × 35 µm

#### Scenario: Invalid value
- **WHEN** the user enters a resolution of 0 and tries to save
- **THEN** the profile is not saved and the resolution field is marked with the reason

### Requirement: Printer manager
"Manage printers…" SHALL open a non-modal window listing all profiles, with New, Duplicate and Delete, and the selected profile's fields, including a checklist of unsupported resin options (a profile is renamed by editing its name). Built-in profiles SHALL be shown read-only, with Duplicate available. Edits to a user profile SHALL be kept in the window until the user chooses Save (validates and writes the file) or Revert; closing the window with unsaved edits SHALL ask whether to save, discard or keep editing. Deleting a profile SHALL ask for confirmation; deleting the current profile SHALL switch to the built-in default. User profile names SHALL be unique.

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
