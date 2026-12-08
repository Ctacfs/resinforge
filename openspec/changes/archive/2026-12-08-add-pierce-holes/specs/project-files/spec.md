## MODIFIED Requirements

### Requirement: Hollowing in projects
Project files SHALL store for every model the Hollow switch, the wall thickness and its drain holes (surface point and
normal in model coordinates, optional tilted axis, diameter, depth mode, depth, offset) with their channels (end point and normal in model coordinates), and the infill settings (switch, cell size, strut
diameter, cross braces).
Reopening a project SHALL restore them exactly; projects without these keys SHALL open with solid models and no holes, holes without a depth mode as Manual,
and projects without infill keys with Infill off
and the default values.

#### Scenario: Hollowing round trip
- **WHEN** a project with a hollowed model, three holes, a channel and infill with a 10 mm cell is saved and reopened
- **THEN** the same settings, holes, channel and infill are shown and slicing gives the same layers
