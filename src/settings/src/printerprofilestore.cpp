#include "resintinker/settings/printerprofilestore.hpp"

#include <QJsonArray>

#include <algorithm>

namespace resintinker::settings {

namespace {
std::string str(const QJsonObject& o, const char* key)
{
    return o.value(QLatin1String(key)).toString().toStdString();
}
} // namespace

std::vector<std::pair<QString, core::PrinterProfile>> PrinterTraits::builtins()
{
    std::vector<std::pair<QString, core::PrinterProfile>> out;
    for (const core::BuiltinPrinter& b : core::builtinPrinters()) {
        out.emplace_back(QString::fromStdString(b.id), b.profile);
    }
    return out;
}

const QStringList& PrinterTraits::knownKeys()
{
    static const QStringList keys{QStringLiteral("name"),          QStringLiteral("vendor"),
                                  QStringLiteral("model"),         QStringLiteral("notes"),
                                  QStringLiteral("resolution"),    QStringLiteral("screenMm"),
                                  QStringLiteral("buildHeightMm"), QStringLiteral("mirror"),
                                  QStringLiteral("orientation"),   QStringLiteral("outputFormat"),
                                  QStringLiteral("formatVersion"), QStringLiteral("unsupportedResinFields")};
    return keys;
}

void PrinterTraits::write(QJsonObject& o, const core::PrinterProfile& p)
{
    o.insert(QStringLiteral("name"), QString::fromStdString(p.name));
    o.insert(QStringLiteral("vendor"), QString::fromStdString(p.vendor));
    o.insert(QStringLiteral("model"), QString::fromStdString(p.model));
    o.insert(QStringLiteral("notes"), QString::fromStdString(p.notes));
    o.insert(QStringLiteral("resolution"), QJsonArray{p.resolutionX, p.resolutionY});
    o.insert(QStringLiteral("screenMm"), QJsonArray{p.screenWidthMm, p.screenDepthMm});
    o.insert(QStringLiteral("buildHeightMm"), p.buildHeightMm);
    o.insert(QStringLiteral("mirror"), QJsonArray{p.mirrorX, p.mirrorY});
    o.insert(QStringLiteral("orientation"), p.orientation == core::ImageOrientation::Portrait
                                                ? QStringLiteral("portrait")
                                                : QStringLiteral("landscape"));
    o.insert(QStringLiteral("outputFormat"), QString::fromStdString(p.outputFormat));
    if (p.formatVersion != 0) {
        o.insert(QStringLiteral("formatVersion"), qint64(p.formatVersion));
    } else {
        o.remove(QStringLiteral("formatVersion"));
    }
    QJsonObject unsupported; // option → the option the printer uses instead ("" = none)
    for (const auto& [k, v] : p.unsupportedResinFields) {
        unsupported.insert(QString::fromStdString(k), QString::fromStdString(v));
    }
    o.insert(QStringLiteral("unsupportedResinFields"), unsupported);
}

void PrinterTraits::read(const QJsonObject& o, core::PrinterProfile& p)
{
    p.name = str(o, "name");
    p.vendor = str(o, "vendor");
    p.model = str(o, "model");
    p.notes = str(o, "notes");
    const QJsonArray res = o.value(QStringLiteral("resolution")).toArray();
    const QJsonArray size = o.value(QStringLiteral("screenMm")).toArray();
    const QJsonArray mirror = o.value(QStringLiteral("mirror")).toArray();
    if (res.size() == 2) {
        p.resolutionX = res[0].toInt();
        p.resolutionY = res[1].toInt();
    }
    if (size.size() == 2) {
        p.screenWidthMm = size[0].toDouble();
        p.screenDepthMm = size[1].toDouble();
    }
    if (o.contains(QStringLiteral("buildHeightMm"))) {
        p.buildHeightMm = o.value(QStringLiteral("buildHeightMm")).toDouble();
    }
    if (mirror.size() == 2) {
        p.mirrorX = mirror[0].toBool();
        p.mirrorY = mirror[1].toBool();
    }
    p.orientation = o.value(QStringLiteral("orientation")).toString() == QLatin1String("portrait")
                        ? core::ImageOrientation::Portrait
                        : core::ImageOrientation::Landscape;
    if (o.contains(QStringLiteral("outputFormat"))) {
        p.outputFormat = str(o, "outputFormat");
    }
    p.formatVersion = std::uint32_t(std::max<qint64>(0, o.value(QStringLiteral("formatVersion")).toInteger()));
    p.unsupportedResinFields.clear(); // missing: everything supported
    const QJsonValue unsupported = o.value(QStringLiteral("unsupportedResinFields"));
    if (unsupported.isObject()) {
        const QJsonObject m = unsupported.toObject();
        for (auto it = m.begin(); it != m.end(); ++it) {
            p.unsupportedResinFields[it.key().toStdString()] = it.value().toString().toStdString();
        }
    } else { // a plain list (early development format): no replacements
        for (const auto& v : unsupported.toArray()) {
            p.unsupportedResinFields[v.toString().toStdString()] = {};
        }
    }
}

} // namespace resintinker::settings
