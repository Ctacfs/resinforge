## ADDED Requirements

### Requirement: Hollowing in projects
Project files SHALL store for every model the Hollow switch, the wall thickness and its drain holes (surface point and
normal in model coordinates, optional tilted axis, diameter, depth) with their channels (end point and normal in model coordinates).
Reopening a project SHALL restore them exactly; projects without these keys SHALL open with solid models and no holes.

#### Scenario: Hollowing round trip
- **WHEN** a project with a hollowed model, three holes and a channel is saved and reopened
- **THEN** the same settings, holes and channel are shown and slicing gives the same layers
