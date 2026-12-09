#include "resinforge/settings/printerprofilestore.hpp"

#include <QJsonArray>

namespace resinforge::settings {

namespace {
std::string str(const QJsonObject& o, const char* key)
{
    return o.value(QLatin1String(key)).toString().toStdString();
}
} // namespace

std::vector<std::pair<QString, core::PrinterProfile>> PrinterTraits::builtins()
{
    return {{QStringLiteral("builtin:anycubic-photon-mono-4k"), core::photonMono4K()}};
}

const QStringList& PrinterTraits::knownKeys()
{
    static const QStringList keys{QStringLiteral("name"),          QStringLiteral("vendor"),
                                  QStringLiteral("model"),         QStringLiteral("notes"),
                                  QStringLiteral("resolution"),    QStringLiteral("screenMm"),
                                  QStringLiteral("buildHeightMm"), QStringLiteral("mirror"),
                                  QStringLiteral("orientation"),   QStringLiteral("outputFormat"),
                                  QStringLiteral("unsupportedResinFields")};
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

} // namespace resinforge::settings
