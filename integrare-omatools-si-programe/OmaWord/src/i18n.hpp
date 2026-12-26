#pragma once

#include <QByteArray>
#include <QIcon>
#include <QPainter>
#include <QPixmap>
#include <QString>
#include <QSvgRenderer>

namespace omaword {

enum class Lang { RO, EN };

inline Lang &currentLang() {
    static Lang lang = Lang::RO;
    return lang;
}

inline void setCurrentLang(Lang lang) {
    currentLang() = lang;
}

inline QString i18n(const char *roText, const char *enText) {
    return currentLang() == Lang::RO ? QString::fromUtf8(roText) : QString::fromUtf8(enText);
}

inline QString trPair(const QString &roText, const QString &enText) {
    return currentLang() == Lang::RO ? roText : enText;
}

inline QString iconSvg(const QString &name, const QString &stroke = QStringLiteral("#C5CFDD")) {
    const QString s = stroke;
    if (name == QStringLiteral("new"))
        return QStringLiteral(
            "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24' fill='none' stroke='%1' stroke-width='1.8' stroke-linecap='round' stroke-linejoin='round'>"
            "<path d='M14 2H6a2 2 0 0 0-2 2v16a2 2 0 0 0 2 2h12a2 2 0 0 0 2-2V8z'/>"
            "<polyline points='14 2 14 8 20 8'/><line x1='12' y1='11' x2='12' y2='17'/><line x1='9' y1='14' x2='15' y2='14'/></svg>").arg(s);
    if (name == QStringLiteral("open"))
        return QStringLiteral(
            "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24' fill='none' stroke='%1' stroke-width='1.8' stroke-linecap='round' stroke-linejoin='round'>"
            "<path d='M22 19a2 2 0 0 1-2 2H4a2 2 0 0 1-2-2V5a2 2 0 0 1 2-2h5l2 3h9a2 2 0 0 1 2 2z'/></svg>").arg(s);
    if (name == QStringLiteral("save"))
        return QStringLiteral(
            "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24' fill='none' stroke='%1' stroke-width='1.8' stroke-linecap='round' stroke-linejoin='round'>"
            "<path d='M19 21H5a2 2 0 0 1-2-2V5a2 2 0 0 1 2-2h11l5 5v11a2 2 0 0 1-2 2z'/>"
            "<polyline points='17 21 17 13 7 13 7 21'/><polyline points='7 3 7 8 15 8'/></svg>").arg(s);
    if (name == QStringLiteral("pdf"))
        return QStringLiteral(
            "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24' fill='none' stroke='%1' stroke-width='1.8' stroke-linecap='round' stroke-linejoin='round'>"
            "<path d='M14 2H6a2 2 0 0 0-2 2v16a2 2 0 0 0 2 2h12a2 2 0 0 0 2-2V8z'/>"
            "<polyline points='14 2 14 8 20 8'/>"
            "<path d='M12 18v-6'/><path d='M9 15l3 3 3-3'/></svg>").arg(s);
    if (name == QStringLiteral("undo"))
        return QStringLiteral(
            "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24' fill='none' stroke='%1' stroke-width='1.9' stroke-linecap='round' stroke-linejoin='round'>"
            "<path d='M3 7v6h6'/><path d='M21 17a9 9 0 0 0-9-9 9 9 0 0 0-6 2.3L3 13'/></svg>").arg(s);
    if (name == QStringLiteral("redo"))
        return QStringLiteral(
            "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24' fill='none' stroke='%1' stroke-width='1.9' stroke-linecap='round' stroke-linejoin='round'>"
            "<path d='M21 7v6h-6'/><path d='M3 17a9 9 0 0 1 9-9 9 9 0 0 1 6 2.3l3 2.7'/></svg>").arg(s);
    if (name == QStringLiteral("outline"))
        return QStringLiteral(
            "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24' fill='none' stroke='%1' stroke-width='1.8' stroke-linecap='round' stroke-linejoin='round'>"
            "<line x1='8' y1='6' x2='21' y2='6'/><line x1='11' y1='12' x2='21' y2='12'/><line x1='11' y1='18' x2='21' y2='18'/>"
            "<circle cx='4' cy='6' r='1'/><circle cx='7' cy='12' r='1'/><circle cx='7' cy='18' r='1'/></svg>").arg(s);
    if (name == QStringLiteral("ai"))
        return QStringLiteral(
            "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24' fill='none' stroke='%1' stroke-width='1.8' stroke-linecap='round' stroke-linejoin='round'>"
            "<path d='M12 3l1.9 4.7L18.5 9.5l-4.6 1.8L12 16l-1.9-4.7L5.5 9.5l4.6-1.8L12 3z'/>"
            "<path d='M19 15l.8 2.2L22 18l-2.2.8L19 21l-.8-2.2L16 18l2.2-.8L19 15z'/></svg>").arg(s);
    if (name == QStringLiteral("focus"))
        return QStringLiteral(
            "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24' fill='none' stroke='%1' stroke-width='1.8' stroke-linecap='round' stroke-linejoin='round'>"
            "<polyline points='15 3 21 3 21 9'/><polyline points='9 21 3 21 3 15'/>"
            "<line x1='21' y1='3' x2='14' y2='10'/><line x1='3' y1='21' x2='10' y2='14'/></svg>").arg(s);
    if (name == QStringLiteral("paper"))
        return QStringLiteral(
            "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24' fill='none' stroke='%1' stroke-width='1.8' stroke-linecap='round' stroke-linejoin='round'>"
            "<circle cx='12' cy='12' r='4'/><path d='M12 2v2'/><path d='M12 20v2'/>"
            "<path d='m4.93 4.93 1.41 1.41'/><path d='m17.66 17.66 1.41 1.41'/>"
            "<path d='M2 12h2'/><path d='M20 12h2'/>"
            "<path d='m6.34 17.66-1.41 1.41'/><path d='m19.07 4.93-1.41 1.41'/></svg>").arg(s);
    if (name == QStringLiteral("moon"))
        return QStringLiteral(
            "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24' fill='none' stroke='%1' stroke-width='1.8' stroke-linecap='round' stroke-linejoin='round'>"
            "<path d='M21 12.79A9 9 0 1 1 11.21 3 7 7 0 0 0 21 12.79z'/></svg>").arg(s);
    if (name == QStringLiteral("align_left"))
        return QStringLiteral(
            "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24' fill='none' stroke='%1' stroke-width='1.9' stroke-linecap='round'>"
            "<line x1='3' y1='6' x2='21' y2='6'/><line x1='3' y1='12' x2='15' y2='12'/><line x1='3' y1='18' x2='18' y2='18'/></svg>").arg(s);
    if (name == QStringLiteral("align_center"))
        return QStringLiteral(
            "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24' fill='none' stroke='%1' stroke-width='1.9' stroke-linecap='round'>"
            "<line x1='3' y1='6' x2='21' y2='6'/><line x1='6' y1='12' x2='18' y2='12'/><line x1='4' y1='18' x2='20' y2='18'/></svg>").arg(s);
    if (name == QStringLiteral("align_right"))
        return QStringLiteral(
            "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24' fill='none' stroke='%1' stroke-width='1.9' stroke-linecap='round'>"
            "<line x1='3' y1='6' x2='21' y2='6'/><line x1='9' y1='12' x2='21' y2='12'/><line x1='6' y1='18' x2='21' y2='18'/></svg>").arg(s);
    if (name == QStringLiteral("align_justify"))
        return QStringLiteral(
            "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24' fill='none' stroke='%1' stroke-width='1.9' stroke-linecap='round'>"
            "<line x1='3' y1='6' x2='21' y2='6'/><line x1='3' y1='12' x2='21' y2='12'/><line x1='3' y1='18' x2='21' y2='18'/></svg>").arg(s);
    if (name == QStringLiteral("list_bullet"))
        return QStringLiteral(
            "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24' fill='none' stroke='%1' stroke-width='1.9' stroke-linecap='round'>"
            "<line x1='9' y1='6' x2='21' y2='6'/><line x1='9' y1='12' x2='21' y2='12'/><line x1='9' y1='18' x2='21' y2='18'/>"
            "<circle cx='4' cy='6' r='1.3' fill='%1' stroke='none'/><circle cx='4' cy='12' r='1.3' fill='%1' stroke='none'/><circle cx='4' cy='18' r='1.3' fill='%1' stroke='none'/></svg>").arg(s);
    if (name == QStringLiteral("list_num"))
        return QStringLiteral(
            "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24' fill='none' stroke='%1' stroke-width='1.9' stroke-linecap='round'>"
            "<line x1='10' y1='6' x2='21' y2='6'/><line x1='10' y1='12' x2='21' y2='12'/><line x1='10' y1='18' x2='21' y2='18'/>"
            "<text x='3' y='8.5' font-size='7' fill='%1' stroke='none' font-family='sans-serif'>1</text>"
            "<text x='3' y='14.5' font-size='7' fill='%1' stroke='none' font-family='sans-serif'>2</text>"
            "<text x='3' y='20.5' font-size='7' fill='%1' stroke='none' font-family='sans-serif'>3</text></svg>").arg(s);
    if (name == QStringLiteral("table"))
        return QStringLiteral(
            "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24' fill='none' stroke='%1' stroke-width='1.8' stroke-linecap='round' stroke-linejoin='round'>"
            "<rect x='3' y='4' width='18' height='16' rx='2'/><line x1='3' y1='10' x2='21' y2='10'/>"
            "<line x1='9' y1='10' x2='9' y2='20'/><line x1='15' y1='10' x2='15' y2='20'/></svg>").arg(s);
    if (name == QStringLiteral("image"))
        return QStringLiteral(
            "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24' fill='none' stroke='%1' stroke-width='1.8' stroke-linecap='round' stroke-linejoin='round'>"
            "<rect x='3' y='4' width='18' height='16' rx='2'/><circle cx='8.5' cy='9.5' r='1.5'/>"
            "<polyline points='21 15 16 10 5 20'/></svg>").arg(s);
    if (name == QStringLiteral("header_footer"))
        return QStringLiteral(
            "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24' fill='none' stroke='%1' stroke-width='1.8' stroke-linecap='round' stroke-linejoin='round'>"
            "<rect x='4' y='3' width='16' height='18' rx='2'/><line x1='7' y1='7' x2='17' y2='7' stroke='%2'/>"
            "<line x1='7' y1='17' x2='17' y2='17' stroke='%2'/></svg>").arg(s, QStringLiteral("#4F8CFF"));
    if (name == QStringLiteral("find"))
        return QStringLiteral(
            "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24' fill='none' stroke='%1' stroke-width='1.9' stroke-linecap='round' stroke-linejoin='round'>"
            "<circle cx='11' cy='11' r='7'/><line x1='21' y1='21' x2='16.65' y2='16.65'/></svg>").arg(s);
    if (name == QStringLiteral("print"))
        return QStringLiteral(
            "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24' fill='none' stroke='%1' stroke-width='1.8' stroke-linecap='round' stroke-linejoin='round'>"
            "<polyline points='6 9 6 2 18 2 18 9'/>"
            "<path d='M6 18H4a2 2 0 0 1-2-2v-5a2 2 0 0 1 2-2h16a2 2 0 0 1 2 2v5a2 2 0 0 1-2 2h-2'/>"
            "<rect x='6' y='14' width='12' height='8'/></svg>").arg(s);
    if (name == QStringLiteral("logo"))
        return QStringLiteral(
            "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24' fill='none'>"
            "<rect x='1' y='1' width='22' height='22' rx='6' fill='#161C26' stroke='#4F8CFF' stroke-width='1.6'/>"
            "<path d='M5.5 7.5l2.4 9h1.4l2.7-6.2 2.7 6.2h1.4l2.4-9h-1.8l-1.5 6.3-2.5-5.7h-1.4l-2.5 5.7-1.5-6.3z' fill='#E6ECF5'/></svg>");
    return QStringLiteral(
        "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24' fill='none' stroke='%1' stroke-width='1.8'>"
        "<circle cx='12' cy='12' r='8'/></svg>").arg(s);
}

inline QIcon makeSvgIcon(const QString &name, const QString &stroke = QStringLiteral("#C5CFDD"), int size = 18) {
    const QString svg = iconSvg(name, stroke);
    QSvgRenderer renderer(svg.toUtf8());
    QPixmap pm(size * 2, size * 2);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    renderer.render(&p);
    pm.setDevicePixelRatio(2.0);
    return QIcon(pm);
}

} // namespace omaword
