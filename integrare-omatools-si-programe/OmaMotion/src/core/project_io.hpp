#pragma once

#include <QString>

namespace omamotion {

struct MotionProject;

class ProjectIO {
public:
    static bool save(const MotionProject &project, const QString &path, QString *errOut = nullptr);
    static bool load(MotionProject &project, const QString &path, QString *errOut = nullptr);
};

} // namespace omamotion
