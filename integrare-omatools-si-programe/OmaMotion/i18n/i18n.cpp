#include "i18n.hpp"

namespace omamotion {

Lang &currentLang() {
    static Lang lang = Lang::Ro;
    return lang;
}

void setLanguage(Lang lang) {
    currentLang() = lang;
}

bool isRo() {
    return currentLang() == Lang::Ro;
}

QString tr(const char *ro, const char *en) {
    return isRo() ? QString::fromUtf8(ro) : QString::fromUtf8(en);
}

QString tr(const QString &ro, const QString &en) {
    return isRo() ? ro : en;
}

} // namespace omamotion
