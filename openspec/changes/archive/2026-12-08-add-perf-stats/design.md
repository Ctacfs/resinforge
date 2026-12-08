# Design

## Decisions

### D1. Process numbers
`ProcessStats` (QML element, `active` bound to the overlay's visibility) samples once per second: resident memory
(Linux `/proc/self/statm`, macOS `task_info`, Windows `GetProcessMemoryInfo`) and process CPU time (`getrusage`,
Windows `GetProcessTimes`); the load is ΔCPU / (Δwall × cores). Nothing runs while the overlay is hidden.

### D2. GPU time
GPU timestamps are enabled on the main window (`QQuickGraphicsConfiguration::setTimestamps`, before the scene graph
starts). The renderer reads `QRhiCommandBuffer::lastCompletedGpuTime()` each frame (the whole window's frame, one or
two frames late) and the item publishes it with the frame statistics; the load is GPU time × frames in the last
second. Without the timestamps feature (or 0 reported) the overlay shows "—" with the API name. Checked on Linux/Mesa:
Vulkan reports them, Qt's OpenGL backend there does not. Timestamp queries cost a few
microseconds per frame.

### D3. Step arrows
`NumberField` gets two small auto-repeat buttons inside its right edge (no focus, so the text is not committed by a
click elsewhere); each click calls the same `stepBy` as the wheel. The text area keeps its width by a wider implicit
width.
