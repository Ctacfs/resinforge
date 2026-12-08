## MODIFIED Requirements

### Requirement: Field input
Transform fields SHALL accept both "." and "," as the decimal separator, SHALL commit on Enter or focus loss, SHALL revert to the current value on Escape or invalid input, and SHALL change by a step with the arrow keys and the mouse wheel while hovered (Move: 1 mm, Rotate: 1°, Scale: 1%; Shift: ×10), and with ▲/▼ arrows inside the field (a click steps once, holding repeats). Every numeric parameter field in the app SHALL behave the same way.

#### Scenario: Comma decimal
- **WHEN** the user types "12,5" in a Move field and presses Enter
- **THEN** the value 12.5 mm is applied

#### Scenario: Invalid input
- **WHEN** the user types text that is not a number and presses Enter
- **THEN** the field shows the current value again and nothing changes

#### Scenario: Step arrows
- **WHEN** the user clicks ▲ on the Move X field
- **THEN** the model moves by 1 mm along X, as with one wheel step
