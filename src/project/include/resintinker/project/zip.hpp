#pragma once

// Thin wrapper over miniz: write entries to a QIODevice, read entries from memory. Keeps miniz out of the
// rest of the code base.

#include <QByteArray>
#include <QString>
#include <QStringList>
#include <memory>
#include <optional>
#include <span>
#include <vector>

class QIODevice;

namespace resintinker::project {

class ZipWriter
{
public:
    // Writes the archive to `device` (open for writing, positioned at 0).
    explicit ZipWriter(QIODevice* device);
    ~ZipWriter();
    ZipWriter(const ZipWriter&) = delete;
    ZipWriter& operator=(const ZipWriter&) = delete;

    // level: 0 (store) to 9.
    bool add(const QString& name, std::span<const char> data, int level, QString* error);
    // Writes the central directory. No further adds.
    bool finish(QString* error);

private:
    struct Impl;
    std::unique_ptr<Impl> m;
};

class ZipReader
{
public:
    ZipReader();
    ~ZipReader();
    ZipReader(const ZipReader&) = delete;
    ZipReader& operator=(const ZipReader&) = delete;

    bool open(QByteArray data, QString* error);
    [[nodiscard]] QStringList entries() const;
    [[nodiscard]] bool contains(const QString& name) const;
    // Decompressed entry, or nullopt (error set) when missing or corrupt.
    std::optional<std::vector<char>> read(const QString& name, QString* error) const;

private:
    struct Impl;
    std::unique_ptr<Impl> m;
};

} // namespace resintinker::project
