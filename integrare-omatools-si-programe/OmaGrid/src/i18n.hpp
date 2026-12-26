#pragma once

#include <QObject>
#include <QString>

namespace omagrid {

enum class Lang {
    RO,
    EN
};

class I18n : public QObject {
    Q_OBJECT
public:
    static I18n &instance();

    Lang lang() const { return m_lang; }
    bool isRo() const { return m_lang == Lang::RO; }
    void setLang(Lang l);
    void toggle();

    QString translate(const char *key) const;
    QString langCode() const { return m_lang == Lang::RO ? QStringLiteral("ro") : QStringLiteral("en"); }

signals:
    void languageChanged(Lang newLang);

private:
    explicit I18n(QObject *parent = nullptr);
    Lang m_lang = Lang::RO;
};

inline QString trs(const char *key) {
    return I18n::instance().translate(key);
}

} // namespace omagrid
