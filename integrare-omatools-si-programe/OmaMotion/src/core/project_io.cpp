#include "project_io.hpp"
#include "model.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QSaveFile>

namespace omamotion {

bool ProjectIO::save(const MotionProject &project, const QString &path, QString *errOut) {
    const QFileInfo fi(path);
    if (!fi.dir().exists()) {
        QDir().mkpath(fi.dir().absolutePath());
    }
    QSaveFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        if (errOut) *errOut = f.errorString();
        return false;
    }
    const QJsonDocument doc(project.toJson());
    const QByteArray payload = doc.toJson(QJsonDocument::Indented);
    if (f.write(payload) != payload.size() || !f.commit()) {
        if (errOut) *errOut = f.errorString();
        return false;
    }
    return true;
}

bool ProjectIO::load(MotionProject &project, const QString &path, QString *errOut) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        if (errOut) *errOut = f.errorString();
        return false;
    }
    QJsonParseError err;
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll(), &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject()) {
        if (errOut) *errOut = err.errorString();
        return false;
    }
    project = MotionProject::fromJson(doc.object());
    return true;
}

} // namespace omamotion
