#include "resintinker/settings/profilestore.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>

namespace resintinker::settings {

namespace detail {

constexpr int kFormat = 1;

QString profilesRoot()
{
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/profiles");
}

QString slug(const QString& name, const QString& fallback)
{
    QString s = name.toLower();
    s.replace(QRegularExpression(QStringLiteral("[^a-z0-9]+")), QStringLiteral("-"));
    s.remove(QRegularExpression(QStringLiteral("^-+|-+$")));
    return s.isEmpty() ? fallback : s.left(60);
}

bool readFile(const QString& path, QByteArray& data)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        return false;
    }
    data = f.readAll();
    return true;
}

bool writeFile(const QString& path, const QByteArray& data, QString* error)
{
    QSaveFile f(path);
    if (!f.open(QIODevice::WriteOnly) || f.write(data) < 0 || !f.commit()) {
        if (error) {
            *error = QStringLiteral("Cannot write %1: %2").arg(path, f.errorString());
        }
        return false;
    }
    return true;
}

bool removeFile(const QString& path)
{
    return !QFile::exists(path) || QFile::remove(path);
}

bool makeDir(const QString& path)
{
    return QDir().mkpath(path);
}

QStringList jsonFiles(const QString& dir)
{
    QStringList out;
    for (const QFileInfo& fi : QDir(dir).entryInfoList({QStringLiteral("*.json")}, QDir::Files, QDir::Name)) {
        out << fi.absoluteFilePath();
    }
    return out;
}

bool fileExists(const QString& path)
{
    return QFileInfo::exists(path);
}

QString completeBaseName(const QString& path)
{
    return QFileInfo(path).completeBaseName();
}

bool parseEnvelope(const QByteArray& data, const QString& kind, QJsonObject& out, QString* error)
{
    QJsonParseError pe{};
    const QJsonDocument doc = QJsonDocument::fromJson(data, &pe);
    if (pe.error != QJsonParseError::NoError) {
        if (error) {
            *error = QStringLiteral("invalid JSON (%1)").arg(pe.errorString());
        }
        return false;
    }
    out = doc.object();
    if (out.value(QStringLiteral("kind")).toString() != kind) {
        if (error) {
            *error = QStringLiteral("not a %1 profile").arg(kind);
        }
        return false;
    }
    return true;
}

QByteArray writeEnvelope(QJsonObject o, const QString& kind, const std::map<std::string, std::string>& extra)
{
    for (const auto& [k, v] : extra) {
        const QJsonDocument d = QJsonDocument::fromJson("[" + QByteArray::fromStdString(v) + "]");
        if (d.isArray() && !d.array().isEmpty() && !o.contains(QString::fromStdString(k))) {
            o.insert(QString::fromStdString(k), d.array().first());
        }
    }
    o.insert(QStringLiteral("format"), kFormat);
    o.insert(QStringLiteral("kind"), kind);
    return QJsonDocument(o).toJson(QJsonDocument::Indented);
}

std::map<std::string, std::string> unknownKeys(const QJsonObject& o, const QStringList& known)
{
    std::map<std::string, std::string> out;
    for (auto it = o.begin(); it != o.end(); ++it) {
        if (it.key() == QLatin1String("format") || it.key() == QLatin1String("kind") ||
            known.contains(it.key())) {
            continue;
        }
        const QByteArray v = QJsonDocument(QJsonArray{it.value()}).toJson(QJsonDocument::Compact);
        out[it.key().toStdString()] = v.mid(1, v.size() - 2).toStdString();
    }
    return out;
}

} // namespace detail

} // namespace resintinker::settings
