#pragma once

#include <QString>

namespace omamotion {

enum class Lang { Ro, En };

Lang &currentLang();
void setLanguage(Lang lang);
bool isRo();
QString tr(const char *ro, const char *en);
QString tr(const QString &ro, const QString &en);

} // namespace omamotion
