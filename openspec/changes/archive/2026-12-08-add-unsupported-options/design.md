# Design

## Decisions

### D1. Stored as resin field keys
`PrinterProfile::unsupportedResinFields` is a list of keys from the resin field table (`bottomLightOffS`, …); unknown
keys are kept (newer versions) and ignored. Missing in a file = empty (all supported). The built-in Photon Mono 4K
gets `["bottomLightOffS"]` (`.pwma` 515/516 has a single "wait time before cure", see `docs/formats/anycubic.md`). A
user profile saved before this change has no list; the user can tick the option in the manager.

### D2. Fallbacks
A small core table maps bottom fields to their normal counterparts (light-off delay, lift height, lift speed).
`printerAdjusted(resin, printer)` returns the resin with unsupported fields replaced by their fallback; the statistics
(print time, time to a layer) use it. Options without a fallback keep their value: the estimate cannot know a firmware
default. The writer already ignores fields its format cannot hold.

### D3. UI
`ParamRow` gets `enabled: !Printers.unsupported(key)` and a tooltip on hover (disabled controls still show tooltips
through a HoverHandler on the row). The "edited" marker and Reset stay usable (the value is still part of the resin
profile and may matter on another printer). The printer manager shows a checklist of all resin number fields under
"Unsupported resin options", read-only for built-in profiles.
