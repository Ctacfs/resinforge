#pragma once

// Viewport display settings: per-category visibility (visible / semi-transparent / hidden) and the opacity of
// semi-transparent categories. Display only: nothing here affects slicing or project files.

#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <vector>

namespace resintinker::core {

enum class ViewCategory { Models, Plate, Raft, Stems, Tips, Holes };
inline constexpr int kViewCategoryCount = 6;

enum class Visibility { Visible, Transparent, Hidden };

struct ViewSettings
{
    std::array<Visibility, kViewCategoryCount> modes{Visibility::Visible, Visibility::Visible,
                                                     Visibility::Visible, Visibility::Visible,
                                                     Visibility::Visible, Visibility::Transparent};
    double opacity = 0.35; // of semi-transparent categories
    bool viewCollapsed = false;
    bool platesCollapsed = false;
    bool leftPanelCollapsed = false;  // mode panel (stored as ui/leftCollapsed)
    bool rightPanelCollapsed = false; // common panel (ui/rightCollapsed)
    bool overhangs = true;       // tint downward faces in the Supports mode
    double overhangAngle = 45.0; // degrees from vertical
    bool islands = true;         // automatic island check
    int islandMinPixels = 2;     // smaller regions are ignored
    bool trapped = true;         // automatic closed-cavity check in the Hollow mode
    bool cursorSection = true;   // section outline and area at the hovered height
    // Collapsed sections of the Supports panel ("tip", "stem", "base", "bracing", "raft"); stored as
    // ui/supportCollapsed.
    std::vector<std::string> supportCollapsed;

    static constexpr double kMinOpacity = 0.1;
    static constexpr double kMaxOpacity = 0.9;
    static constexpr double kMinOverhangAngle = 10.0;
    static constexpr double kMaxOverhangAngle = 80.0;
    static constexpr int kMinIslandPixels = 1;
    static constexpr int kMaxIslandPixels = 100;

    [[nodiscard]] Visibility mode(ViewCategory c) const { return modes[static_cast<std::size_t>(c)]; }
    void setMode(ViewCategory c, Visibility v) { modes[static_cast<std::size_t>(c)] = v; }
    [[nodiscard]] bool hidden(ViewCategory c) const { return mode(c) == Visibility::Hidden; }
    // Alpha for drawing (1 when visible, `opacity` when semi-transparent, 0 when hidden).
    [[nodiscard]] float alpha(ViewCategory c) const
    {
        switch (mode(c)) {
        case Visibility::Visible:
            return 1.0f;
        case Visibility::Transparent:
            return static_cast<float>(opacity);
        case Visibility::Hidden:
            break;
        }
        return 0.0f;
    }
    void clamp()
    {
        opacity = std::isfinite(opacity) ? std::clamp(opacity, kMinOpacity, kMaxOpacity) : 0.35;
        overhangAngle = std::isfinite(overhangAngle)
                            ? std::clamp(overhangAngle, kMinOverhangAngle, kMaxOverhangAngle)
                            : 45.0;
        islandMinPixels = std::clamp(islandMinPixels, kMinIslandPixels, kMaxIslandPixels);
    }
    bool operator==(const ViewSettings&) const = default;
};

} // namespace resintinker::core
