#include "ui/pixel_icons.h"

#include "bravoge/ui/theme.h"

#include <QColor>
#include <QPainter>

namespace bravoge {

namespace {

// One 12x12 pattern per icon. '.' is transparent; every other letter is a
// palette colour (see patternColor). Patterns are kept ASCII and 12 chars wide.
const char *patternFor(PixelIcon icon) {
    switch (icon) {
    case PixelIcon::Scene:
        return "............"
               ".tttttttttt."
               ".t........t."
               ".t...l....t."
               ".t...ll...t."
               ".t...lll..t."
               ".t...ll...t."
               ".t...l....t."
               ".t........t."
               ".tttttttttt."
               "..m......m.."
               "..mm....mm..";
    case PixelIcon::Code:
        return "............"
               ".......l...."
               "..tt...l.tt."
               ".tt....l..tt"
               "tt.....l..tt"
               ".tt....l..tt"
               "..tt...l.tt."
               ".......l...."
               "............"
               "............"
               "............"
               "............";
    case PixelIcon::Sprites:
        return "............"
               "............"
               "..llllllll.."
               ".llllllllll."
               ".ll.mlll.ml."
               ".llllllllll."
               ".lll.pp.lll."
               "..ll....ll.."
               "..ww....ww.."
               "............"
               "............"
               "............";
    case PixelIcon::Map:
        return "............"
               ".lllll.mmmm."
               ".lllll.mmmm."
               ".lllll.mmmm."
               ".lllll.mmmm."
               ".lllll.mmmm."
               "............"
               ".wwwww.pppp."
               ".wwwww.pppp."
               ".wwwww.pppp."
               ".wwwww.pppp."
               "............";
    case PixelIcon::Audio:
        return "............"
               "............"
               "....ll......"
               "...lll...l.."
               ".tttttt..l.l"
               ".tttttt..l.l"
               ".tttttt..l.l"
               "...lll...l.."
               "....ll......"
               "............"
               "............"
               "............";
    case PixelIcon::Rooms:
        return "............"
               "...tttttt..."
               "...t....t..."
               "...t....t..."
               "...t....t..."
               "...t..llt..."
               "...t....t..."
               "...t....t..."
               "...t....t..."
               "...tttttt..."
               "...wwwwww..."
               "............";
    case PixelIcon::Ui:
        return "............"
               ".tttttttttt."
               ".t........t."
               ".t.llllll.t."
               ".t.llllll.t."
               ".t........t."
               ".t..mmmm..t."
               ".t........t."
               ".t.tttttt.t."
               ".t........t."
               ".tttttttttt."
               "............";
    case PixelIcon::ThreeD:
        return "............"
               "....pppp...."
               "..pp....pp.."
               ".pp......pp."
               ".pp......pp."
               "..pp....pp.."
               "...pppppp..."
               "...pp..pp..."
               "...pp..pp..."
               "...pp..pp..."
               "..pppp.pppp."
               "............";
    case PixelIcon::Play:
        return "............"
               "............"
               "..ll........"
               "..llll......"
               "..llllll...."
               "..llllllll.."
               "..llllllll.."
               "..llllll...."
               "..llll......"
               "..ll........"
               "............"
               "............";
    case PixelIcon::Stop:
        return "............"
               "............"
               "..eeeeeeee.."
               "..eeeeeeee.."
               "..eeeeeeee.."
               "..eeeeeeee.."
               "..eeeeeeee.."
               "..eeeeeeee.."
               "..eeeeeeee.."
               "..eeeeeeee.."
               "............"
               "............";
    case PixelIcon::Save:
        return "............"
               ".wwwwwwwwww."
               ".wttwwwwttw."
               ".wttwwwwttw."
               ".wwwwwwwwww."
               ".wwwwwwwwww."
               ".wttttttttw."
               ".wttttttttw."
               ".wttttttttw."
               ".wttttttttw."
               ".wwwwwwwwww."
               "............";
    case PixelIcon::Export:
        return "............"
               ".....ll....."
               "....llll...."
               "...llllll..."
               ".....ll....."
               ".....ll....."
               ".wwwwwwwwww."
               ".w........w."
               ".w........w."
               ".wwwwwwwwww."
               "............"
               "............";
    case PixelIcon::Object:
        return "............"
               ".....tt....."
               "....tttt...."
               "...tttttt..."
               "..tttttttt.."
               ".tttttttttt."
               "..tttttttt.."
               "...tttttt..."
               "....tttt...."
               ".....tt....."
               "............"
               "............";
    case PixelIcon::Script:
        return "............"
               "..tttttttt.."
               "..t......t.."
               "..t.llll.t.."
               "..t......t.."
               "..t.llll.t.."
               "..t......t.."
               "..t.llll.t.."
               "..t......t.."
               "..tttttttt.."
               "............"
               "............";
    }
    return "............";
}

QColor patternColor(char c) {
    switch (c) {
    case 't': return Theme::Text();
    case 'm': return Theme::Muted();
    case 'l': return Theme::Lime();
    case 'w': return Theme::Warm();
    case 'p': return Theme::Pink();
    case 's': return Theme::Success();
    case 'e': return Theme::Error();
    case 'd': return Theme::Bg();
    case 'r': return Theme::Raised();
    default: return QColor();
    }
}

} // namespace

QPixmap pixelIconPixmap(PixelIcon icon, int scale, bool disabled) {
    if (scale < 1) scale = 1;
    const int side = 12 * scale;
    QPixmap pm(side, side);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, false);
    const QColor offColor(QStringLiteral("#5B6474"));
    const char *rows = patternFor(icon);
    for (int row = 0; row < 12; ++row) {
        for (int col = 0; col < 12; ++col) {
            const char c = rows[row * 12 + col];
            if (c == '.' || c == '\0') continue;
            p.fillRect(col * scale, row * scale, scale, scale,
                       disabled ? offColor : patternColor(c));
        }
    }
    p.end();
    return pm;
}

QIcon pixelIcon(PixelIcon icon) {
    QIcon out;
    out.addPixmap(pixelIconPixmap(icon, 2, false), QIcon::Normal, QIcon::Off);
    out.addPixmap(pixelIconPixmap(icon, 2, false), QIcon::Normal, QIcon::On);
    out.addPixmap(pixelIconPixmap(icon, 2, true), QIcon::Disabled, QIcon::Off);
    out.addPixmap(pixelIconPixmap(icon, 2, true), QIcon::Disabled, QIcon::On);
    return out;
}

} // namespace bravoge
