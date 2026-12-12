#pragma once

// Locating and starting external programs (UVtools) without waiting for them.

#include <QString>
#include <QStringList>

namespace ExternalTools {

// Where UVtools is looked for when no path is set, in order: executables on the PATH, AppImages in the usual
// folders (newest version first), Windows install folders. Only existing files are returned.
QStringList uvtoolsCandidates();

// The configured path when it names an executable file, else the first of `candidates`; empty when none.
QString findUvtools(const QString& configured, const QStringList& candidates);
QString findUvtools(const QString& configured);

// Of AppImage file names in one folder ("UVtools_linux-x64_6.0.1.AppImage", …), the newest version.
QString newestAppImage(QStringList names);

// Starts `program` with `arguments` detached from ResinTinker. Returns an empty string on success, else the reason.
QString startDetached(const QString& program, const QStringList& arguments);

} // namespace ExternalTools
