#pragma once

// Built-in printer description. Later this becomes a user-editable profile.
struct PrinterProfile
{
    const char* name;
    float plateWidthMm;  // X
    float plateDepthMm;  // Y
    float buildHeightMm; // Z
    int resolutionX;
    int resolutionY;
};

inline constexpr PrinterProfile kPhotonMono4K{"Anycubic Photon Mono 4K", 134.4f, 84.0f, 165.0f, 3840, 2400};
