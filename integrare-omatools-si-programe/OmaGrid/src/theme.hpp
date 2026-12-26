#pragma once

#include <QColor>
#include <QString>

namespace omagrid::theme {

inline const QColor kCanvas{QStringLiteral("#0B0E13")};
inline const QColor kPanel{QStringLiteral("#11161E")};
inline const QColor kSurface{QStringLiteral("#161C26")};
inline const QColor kBorder{QStringLiteral("#222B38")};
inline const QColor kText{QStringLiteral("#E6ECF5")};
inline const QColor kMuted{QStringLiteral("#8B97A8")};
inline const QColor kAccent{QStringLiteral("#4F8CFF")};
inline const QColor kAccentHover{QStringLiteral("#60A5FA")};
inline const QColor kSuccess{QStringLiteral("#22C55E")};
inline const QColor kWarn{QStringLiteral("#F59E0B")};
inline const QColor kError{QStringLiteral("#EF4444")};
inline const QColor kGridLine{QStringLiteral("#1C2330")};
inline const QColor kSelBg{QColor(79, 140, 255, 42)};

QString buildStyleSheet();

} // namespace omagrid::theme
