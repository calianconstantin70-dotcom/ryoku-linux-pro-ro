#pragma once

#include <QString>

namespace omamotion {

enum class Lang { Ro, En };

inline Lang &currentLang() {
    static Lang lang = Lang::Ro;
    return lang;
}

inline void setLanguage(Lang lang) {
    currentLang() = lang;
}

inline bool isRo() {
    return currentLang() == Lang::Ro;
}

inline QString tr(const char *ro, const char *en) {
    return isRo() ? QString::fromUtf8(ro) : QString::fromUtf8(en);
}

inline QString tr(const QString &ro, const QString &en) {
    return isRo() ? ro : en;
}

} // namespace omamotion
