## MODIFIED Requirements

### Requirement: Resin profile contents
A resin profile SHALL hold: a name, optional vendor, material type, colour and notes, a "best for" list of printer names, the layer height, the anti-aliasing level (1, 2, 4 or 8), the number of bottom layers, the bottom and normal exposure times, the bottom and normal light-off delays, the bottom and normal lift heights and lift speeds (first, slow stage), the bottom and normal second-stage lift heights and speeds (second height 0 = one stage), the bottom and normal retract speeds and slow retract speeds (the second retract stage, near the vat), the number of transition layers (exposure stepping from the bottom to the normal value), the XY compensation and the elephant foot compensation. Values SHALL be validated: layer height 0.01–0.30 mm, exposure 0.1–300 s, bottom layers 0–100, transition layers 0–100, delays 0–120 s, lift height 0.5–30 mm, second-stage lift height 0–30 mm, speeds 0.1–20 mm/s (a file without the two-stage values loads as one stage: second heights 0, the new retract speeds equal to the retract speed), XY compensation −0.50–+0.50 mm, elephant foot compensation 0–1.00 mm (both 0 when missing in a file), a non-empty name; invalid values SHALL be refused with the reason shown at the field.

#### Scenario: Invalid exposure
- **WHEN** the user enters an exposure of 0 s
- **THEN** the value is refused, the field shows the allowed range, and the previous value stays in effect

#### Scenario: Old profile is single-stage
- **WHEN** a resin profile saved before two-stage lifts is loaded
- **THEN** both second lift heights are 0 and the print time estimate is unchanged
