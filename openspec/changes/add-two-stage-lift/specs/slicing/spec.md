## MODIFIED Requirements

### Requirement: Print statistics
After slicing, the panel SHALL show the number of layers, the total height, the resin volume (sum over layers of the lit pixel coverage × pixel area × layer height, in ml), the largest layer area and the estimated print time. The time estimate SHALL sum, per layer, the exposure (bottom, transition stepping linearly from bottom to normal, normal), the light-off delay, and the lift and retract movement times (up: the first lift height at the first lift speed, then the second lift height at the second lift speed; down: the second-stage distance at the retract speed, then the first-stage distance at the slow retract speed). A bottom option the current printer does not support SHALL count as its normal counterpart (light-off delay, lift height, lift speed). The same per-layer times summed up to a layer SHALL give the time at which that layer is finished; the print time is that of the last layer.

#### Scenario: Print time
- **WHEN** 100 layers are sliced with 6 bottom layers (35 s, lift 8 mm at 1 mm/s), normal 2.5 s with 6 mm at 2 mm/s, retract 3 mm/s, light-off 1.0 / 0.5 s, no transition layers
- **THEN** the estimate equals 6 × (35 + 1 + 8 + 8/3) + 94 × (2.5 + 0.5 + 3 + 2) seconds

#### Scenario: Unsupported bottom light-off delay
- **WHEN** the resin has a bottom light-off delay of 5 s and a normal one of 1 s, with 6 bottom layers, on the Photon
  Mono 4K
- **THEN** the estimate counts 1 s of light-off for every layer, bottom layers included

#### Scenario: Two-stage lift time
- **WHEN** normal layers lift 2 mm at 1 mm/s, then 4 mm at 4 mm/s, and retract at 5 mm/s, then 2 mm/s
- **THEN** each normal layer's movement takes 2 + 1 + 0.8 + 1 = 4.8 s
