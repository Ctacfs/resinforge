#include "externaltools.h"

#include <QCollator>
#include <QDir>
#include <QFileInfo>
#include <QProcess>
#include <QStandardPaths>

#include <algorithm>

namespace ExternalTools {
namespace {

bool isExecutableFile(const QString& path)
{
    const QFileInfo fi(path);
    return fi.exists() && fi.isFile() && fi.isExecutable();
}

} // namespace

QString newestAppImage(QStringList names)
{
    if (names.isEmpty()) {
        return {};
    }
    QCollator collator;
    collator.setNumericMode(true);
    std::sort(names.begin(), names.end(), [&](const QString& a, const QString& b) { return collator.compare(a, b) < 0; });
    return names.back();
}

QStringList uvtoolsCandidates()
{
    QStringList out;
    for (const QString& name : {QStringLiteral("uvtools"), QStringLiteral("UVtools")}) {
        const QString p = QStandardPaths::findExecutable(name);
        if (!p.isEmpty() && !out.contains(p)) {
            out.append(p);
        }
    }
    const QString home = QDir::homePath();
    for (const QString& dir : {home + QStringLiteral("/Applications"), home + QStringLiteral("/.local/bin"),
                               QStringLiteral("/opt"), QStringLiteral("/opt/uvtools"), QStringLiteral("/opt/UVtools")}) {
        const QDir d(dir);
        const QString newest =
            newestAppImage(d.entryList({QStringLiteral("UVtools*.AppImage"), QStringLiteral("uvtools*.AppImage")},
                                       QDir::Files));
        if (!newest.isEmpty()) {
            out.append(d.filePath(newest));
        }
    }
#ifdef Q_OS_WIN
    for (const QString& base : {qEnvironmentVariable("ProgramFiles"), qEnvironmentVariable("ProgramW6432"),
                                qEnvironmentVariable("LOCALAPPDATA") + QStringLiteral("/Programs")}) {
        if (base.isEmpty()) {
            continue;
        }
        const QString p = QDir(base).filePath(QStringLiteral("UVtools/UVtools.exe"));
        if (QFileInfo::exists(p) && !out.contains(p)) {
            out.append(p);
        }
    }
#endif
    out.erase(std::remove_if(out.begin(), out.end(), [](const QString& p) { return !isExecutableFile(p); }),
              out.end());
    return out;
}

QString findUvtools(const QString& configured, const QStringList& candidates)
{
    const QString c = configured.trimmed();
    if (!c.isEmpty()) {
        return isExecutableFile(c) ? QFileInfo(c).absoluteFilePath() : QString();
    }
    return candidates.isEmpty() ? QString() : candidates.front();
}

QString findUvtools(const QString& configured)
{
    return findUvtools(configured, configured.trimmed().isEmpty() ? uvtoolsCandidates() : QStringList{});
}

QString startDetached(const QString& program, const QStringList& arguments)
{
    if (!isExecutableFile(program)) {
        return QObject::tr("%1 is not an executable file.").arg(program);
    }
    QProcess p;
    p.setProgram(program);
    p.setArguments(arguments);
    p.setWorkingDirectory(QFileInfo(program).absolutePath());
    p.setStandardInputFile(QProcess::nullDevice());
    p.setStandardOutputFile(QProcess::nullDevice());
    p.setStandardErrorFile(QProcess::nullDevice());
    if (!p.startDetached()) {
        return p.errorString();
    }
    return {};
}

} // namespace ExternalTools
