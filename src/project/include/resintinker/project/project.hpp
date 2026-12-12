#pragma once

// ResinTinker project files (.rtproj): a ZIP container with project.json and embedded model files under
// models/. Layout notes: docs/formats/project.md. Qt Core only (no GUI).

#include "resintinker/core/placement.hpp"
#include "resintinker/core/printer.hpp"
#include "resintinker/core/resin.hpp"
#include "resintinker/core/hollow.hpp"
#include "resintinker/core/support.hpp"
#include "resintinker/project/zip.hpp"

#include <QByteArray>
#include <QJsonObject>
#include <QString>
#include <atomic>
#include <memory>
#include <optional>
#include <span>
#include <stop_token>
#include <vector>

class QIODevice;

namespace resintinker::project {

inline constexpr int kFormatVersion = 1;
inline constexpr int kChecksumVersion = 1;
inline constexpr const char* kProjectEntry = "project.json";
// Optional preview of the models as placed (PNG), for the Home screen.
inline constexpr const char* kThumbnailEntry = "thumbnail.png";

// What the Home screen shows about a project without loading its models; every field is optional.
struct ProjectSummary
{
    int models = -1;          // -1: unknown
    QString printer;
    QString resin;
    double printSeconds = -1; // -1: no current slice when saved
    int layers = -1;
    bool operator==(const ProjectSummary&) const = default;
};

struct SourceRecord
{
    QString key; // referenced by ModelRecord::source
    bool embedded = false;
    QString relative; // linked: path relative to the project file's directory, '/' separators
    QString absolute; // linked: absolute path at save time
    QString entry;    // embedded: entry name in the container
    QString sha256;   // lowercase hex
    qint64 size = 0;
    QString extension; // lowercase, no dot
};

struct ModelRecord
{
    QString source;
    QString name;
    core::Placement placement;
    std::shared_ptr<const core::SupportSet> supports; // null: none
    std::shared_ptr<const core::HollowState> hollow;  // null: solid, no drain holes
};

struct ProfileRecord
{
    QString id;
    QString name;
    QString checksum; // of the print-relevant values (see printerChecksum / resinChecksum)
    QJsonObject values;
    [[nodiscard]] bool present() const { return !values.isEmpty(); }
};

struct ProjectDoc
{
    std::vector<SourceRecord> sources;
    std::vector<ModelRecord> models;
    ProfileRecord printer;
    ProfileRecord resin;         // the effective values (stored profile + unsaved edits)
    QString resinStoredChecksum; // checksum of the resin profile as stored, without the unsaved edits
    core::SupportPlate supportPlate;
    QJsonObject camera;   // opaque to this library
    QString originalPath; // recovery copies: the project file the session belongs to
    QString appVersion;
    int checksumVersion = kChecksumVersion;
    ProjectSummary summary;
};

QByteArray toJson(const ProjectDoc& doc);
bool fromJson(const QByteArray& data, ProjectDoc& doc, QString* error);

QJsonObject placementToJson(const core::Placement& p);
QJsonObject supportsToJson(const core::SupportSet& set);
bool supportsFromJson(const QJsonObject& o, core::SupportSet& set);
QJsonObject hollowToJson(const core::HollowState& state);
bool hollowFromJson(const QJsonObject& o, core::HollowState& state);
QJsonObject supportPlateToJson(const core::SupportPlate& p);
core::SupportPlate supportPlateFromJson(const QJsonObject& o);
bool placementFromJson(const QJsonObject& o, core::Placement& p);

struct EmbeddedFile
{
    QString entry;
    std::shared_ptr<const std::vector<char>> bytes;
};

// Writes the container to `device`. Embedded files with the same entry are written once. `done`/`total`
// (bytes of embedded data) may be observed from another thread.
bool writeContainer(QIODevice* device, const ProjectDoc& doc, const std::vector<EmbeddedFile>& files,
                    QString* error, std::stop_token stop = {}, std::atomic<qint64>* done = nullptr);

class Container
{
public:
    bool open(QByteArray data, QString* error);
    [[nodiscard]] const ProjectDoc& doc() const { return m_doc; }
    std::optional<std::vector<char>> read(const QString& entry, QString* error) const
    {
        return m_zip.read(entry, error);
    }

private:
    ZipReader m_zip;
    ProjectDoc m_doc;
};

// Linked sources: the existing file for `s`, looked up relative to `projectDir` first, then by the absolute
// path; empty when neither exists.
QString resolveLinked(const SourceRecord& s, const QString& projectDir);
// Path of `file` relative to `projectDir` with '/' separators.
QString relativePath(const QString& projectDir, const QString& file);

// Entry name for an embedded model file.
QString embeddedEntry(const QString& sha256, const QString& extension);
QString sha256Hex(std::span<const char> data);

// Checksums over the print-relevant fields only (names, notes, vendor and "best for" are excluded).
QString printerChecksum(const core::PrinterProfile& p);
QString resinChecksum(const core::ResinProfile& r);

QJsonObject printerValues(const core::PrinterProfile& p);
QJsonObject resinValues(const core::ResinProfile& r);
bool printerFromValues(const QJsonObject& o, core::PrinterProfile& p);
bool resinFromValues(const QJsonObject& o, core::ResinProfile& r);

struct FieldDiff
{
    QString field; // display name
    QString projectValue;
    QString localValue;
};
std::vector<FieldDiff> printerDiff(const core::PrinterProfile& project, const core::PrinterProfile& local);
std::vector<FieldDiff> resinDiff(const core::ResinProfile& project, const core::ResinProfile& local);

} // namespace resintinker::project
