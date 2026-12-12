## MODIFIED Requirements

### Requirement: Open in UVtools
The Slice panel SHALL offer "Open in UVtools" (a compact "UVtools ↗" button in the row of *Export…*, so the resin fields below keep their space), enabled under the same conditions as *Export…*. It SHALL write the current result in the printer's output format without a save dialog and without the warnings confirmation, then start UVtools with the file as its argument, detached from ResinTinker. When the current result was already written by *Export…* or "Open in UVtools" and the file still exists, that file SHALL be opened without writing again. Otherwise the file SHALL be written to ResinTinker's cache folder (`uvtools/` in the user cache directory) under the first model's name with the format's extension; after each write only the newest 10 files there SHALL be kept. Writing SHALL show progress and be cancellable like *Export…*.

#### Scenario: Open a new result
- **WHEN** the user slices the mug and clicks "Open in UVtools"
- **THEN** `leaf_mug.pwma` is written to the cache folder and UVtools starts with that file

#### Scenario: Already exported
- **WHEN** the user exported the current result to `~/prints/leaf_mug.pwma` and then clicks "Open in UVtools"
- **THEN** UVtools starts with `~/prints/leaf_mug.pwma` and nothing is written

#### Scenario: Cache limit
- **WHEN** "Open in UVtools" writes an 11th file to the cache folder
- **THEN** the oldest file there is deleted
