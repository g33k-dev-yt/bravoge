#pragma once

#include <QIcon>
#include <QPixmap>

namespace bravoge {

/// Tiny pixel-art glyphs drawn from 12x12 patterns, so the tool rail and the
/// Play/Stop toolbar keep the crisp look of a handheld console UI at any DPI
/// (each pattern cell becomes a 2x2 or 3x3 block; no smoothing).
enum class PixelIcon {
    Scene,   // monitor with a play triangle
    Code,    // </> brackets
    Sprites, // little creature
    Map,     // four tiles
    Audio,   // speaker with waves
    Rooms,   // door
    Ui,      // window with a button
    ThreeD,  // cube on a pedestal
    Play,
    Stop,
    Save,
    Export,
    Object,
    Script,
};

/// Enabled icon at `scale` device pixels per pattern cell (2 -> 24x24).
QPixmap pixelIconPixmap(PixelIcon icon, int scale = 2, bool disabled = false);

/// QIcon carrying a normal and a disabled pixmap (24x24), for buttons.
QIcon pixelIcon(PixelIcon icon);

} // namespace bravoge
