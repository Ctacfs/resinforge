## ADDED Requirements

### Requirement: Supports in projects
Project files SHALL store the supports of every model (kind, tip points and normals in model coordinates, the profile values they were created with), the plate-wide raft and lift settings, and the "changed after supports were placed" mark. Reopening a project SHALL restore them exactly.

#### Scenario: Supports round trip
- **WHEN** a project with 300 supports, including bridges, is saved and reopened
- **THEN** the same supports, raft and lift are shown and slicing gives the same layers
