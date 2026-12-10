## MODIFIED Requirements

### Requirement: Supports in projects
Project files SHALL store the supports of every model (kind, tip points and normals in model coordinates, trunk top
positions in model coordinates, branches with their tips and node heights, the profile values they were created
with, including bracing), the plate-wide raft and lift settings (including a negative chamfer), and the "changed
after supports were placed" mark. Reopening a project SHALL restore them exactly. Supports saved before bracing
existed SHALL open without braces.

#### Scenario: Supports round trip
- **WHEN** a project with 300 supports, including bridges, dragged tips and supports with branches, is saved and reopened
- **THEN** the same supports, raft and lift are shown and slicing gives the same layers

#### Scenario: Project from before bracing
- **WHEN** a project saved before bracing existed is opened
- **THEN** its supports have no braces and slicing gives the same layers as before
