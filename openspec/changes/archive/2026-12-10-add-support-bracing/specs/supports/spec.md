## ADDED Requirements

### Requirement: Cross bracing
Columns of a model that stand on the raft or the plate SHALL be tied to neighbouring columns of the same model by
X braces when their trunks are long. A pair of trunks SHALL be braced when their axes are at most the brace maximum
distance apart and their common span (above the bases, below the lower trunk top) is longer than the maximum length
without a brace; the span SHALL then be divided into equal bays no longer than that length, each with two crossing
diagonal braces of the brace diameter. Diagonals SHALL be no flatter than the maximum brace angle from vertical
(default 45°): when the trunks are far apart the bays SHALL be made taller, even beyond the maximum length without a
brace, and a pair whose common span is too short for one such bay SHALL NOT be braced. Each trunk SHALL have at most
its maximum number of braced neighbours, nearest first. Diagonals that would pass through the model SHALL be left
out. A pair uses the smaller distance, length, angle and diameter of its two supports. Braces SHALL be shown in the Support stems view category, SHALL NOT be pickable, and
SHALL be sliced and exported with the supports. A maximum of 0 braces per trunk SHALL turn bracing off for that
support.

#### Scenario: Two long trunks
- **WHEN** two columns 6 mm apart have 25 mm of common trunk and the brace settings are 10 mm distance, 10 mm length,
  2 braces
- **THEN** they are joined by three bays of X braces, each about 8.3 mm high

#### Scenario: Distant trunks
- **WHEN** two columns 10 mm apart have 25 mm of common trunk with a 10 mm maximum length and a 45° maximum angle
- **THEN** they are joined by two bays of 12.5 mm, so no diagonal is flatter than 45°

#### Scenario: Short trunks
- **WHEN** two columns 6 mm apart have 8 mm of common trunk with a 10 mm maximum length
- **THEN** no braces are added

#### Scenario: Link limit
- **WHEN** five columns stand 5 mm from a central column whose maximum is 2 braces
- **THEN** the central column is braced to its two nearest neighbours only

#### Scenario: Brace through the model
- **WHEN** a part of the model hangs between two long trunks
- **THEN** the diagonals that would cross it are left out and the others remain

#### Scenario: Braces follow edits
- **WHEN** a braced support is deleted or moved
- **THEN** the braces are rebuilt at once and undo brings the previous braces back

## MODIFIED Requirements

### Requirement: Raft and lift
A model with supports SHALL be lifted above the raft by the lift height (default 5 mm), and the supports of each model SHALL stand on a raft with a height and a chamfered edge. The raft SHALL be either merged (default: the outline, convex hull, of the support bases expanded by a margin) or separate (a pad under each support base, its radius expanded by the margin). The chamfer SHALL be signed: a positive chamfer makes the raft bottom wider than its top by that amount (default 1 mm), a negative one narrower (an undercut for a scraper), limited so the bottom still extends at least 0.5 mm beyond the support bases; 0 gives a vertical edge. Raft enabled, merged/separate, height (default 1 mm), margin (default 2 mm), chamfer (−10 to 10 mm) and lift SHALL be plate-wide settings in a collapsible Raft and lift section of the Supports panel. Adding the first support to a model SHALL lift it; removing its last support SHALL leave the model where it is.

#### Scenario: First support lifts the model
- **WHEN** the user adds the first support to a model resting on the plate
- **THEN** the model is lifted so its lowest point is the lift height above the raft top, and the support stands on the raft

#### Scenario: Separate raft pads
- **WHEN** the raft is set to separate and a model has two columns 12 mm apart
- **THEN** each column stands on its own pad and the plate between them stays empty

#### Scenario: Delete with X
- **WHEN** two supports are selected and the user presses X
- **THEN** both are removed in one undoable step

#### Scenario: No raft
- **WHEN** the raft is disabled
- **THEN** support bases stand directly on the plate

#### Scenario: Negative chamfer
- **WHEN** the chamfer is −0.5 mm and the raft is sliced
- **THEN** the first raft layer is 0.5 mm narrower on each side than the top raft layer

### Requirement: Support profiles
Support geometry SHALL come from support profiles, shown in collapsible sections: **Tip** (contact diameter,
penetration, tip length), **Stem** (stem diameter, branch diameter, maximum branch angle from vertical), **Base**
(base diameter, base height) and **Bracing** (brace diameter, maximum distance between braced trunks, maximum trunk
length without a brace, maximum braces per trunk, maximum brace angle). Whether each section is expanded SHALL be
remembered. Built-in
profiles Light (contact 0.25 mm, stem 0.8 mm, branch 0.6 mm, brace 0.5 mm), Medium (0.35 mm, 1.0 mm, 0.7 mm, 0.6 mm)
and Heavy (0.5 mm, 1.4 mm, 1.0 mm, 0.8 mm) SHALL be provided (penetration 0.2 mm, tip length 2 mm, maximum branch
angle 45°; bracing 10 mm distance, 10 mm length, 2 braces for Light and Medium, 12 mm, 12 mm, 3 for Heavy, maximum
brace angle 45°). The user
SHALL be able to edit values on the fly (used for new supports and branches), save to a user profile, save as a new
profile, delete user profiles, and **export a profile to a JSON file and import profiles from such files**. Placed
supports SHALL keep the values they were created with; a new branch SHALL use the values of its support.

#### Scenario: Export and import
- **WHEN** the user exports a support profile and imports the file on another computer
- **THEN** the profile appears there with the same values

#### Scenario: Profile edit does not change placed supports
- **WHEN** the user changes the stem diameter after placing supports
- **THEN** existing supports keep their stem diameter and new supports use the new one

#### Scenario: Profile without the new fields
- **WHEN** a support profile JSON file without branch diameter, maximum angle or the bracing fields is imported
- **THEN** it gets the Medium values for those fields

#### Scenario: Collapsed section remembered
- **WHEN** the user collapses the Tip section and restarts the application
- **THEN** the Tip section is still collapsed and the other sections are as they were
