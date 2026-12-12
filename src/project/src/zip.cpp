#include "resintinker/project/zip.hpp"

#include <QIODevice>
#include <cstring>
#include <miniz.h>

namespace resintinker::project {

namespace {
QString zipError(mz_zip_archive& zip)
{
    return QString::fromLatin1(mz_zip_get_error_string(mz_zip_get_last_error(&zip)));
}

size_t writeToDevice(void* opaque, mz_uint64 offset, const void* buffer, size_t n)
{
    auto* device = static_cast<QIODevice*>(opaque);
    if (device->pos() != static_cast<qint64>(offset) && !device->seek(static_cast<qint64>(offset))) {
        return 0;
    }
    const qint64 written = device->write(static_cast<const char*>(buffer), static_cast<qint64>(n));
    return written == static_cast<qint64>(n) ? n : 0;
}
} // namespace

struct ZipWriter::Impl
{
    mz_zip_archive zip{};
    bool open = false;
};

ZipWriter::ZipWriter(QIODevice* device) : m(std::make_unique<Impl>())
{
    m->zip.m_pWrite = &writeToDevice;
    m->zip.m_pIO_opaque = device;
    m->open = mz_zip_writer_init_v2(&m->zip, 0, MZ_ZIP_FLAG_WRITE_ZIP64) != 0;
}

ZipWriter::~ZipWriter()
{
    if (m->open) {
        mz_zip_writer_end(&m->zip);
    }
}

bool ZipWriter::add(const QString& name, std::span<const char> data, int level, QString* error)
{
    if (!m->open) {
        if (error) {
            *error = QStringLiteral("cannot start the archive");
        }
        return false;
    }
    const QByteArray n = name.toUtf8();
    if (!mz_zip_writer_add_mem_ex(&m->zip, n.constData(), data.data(), data.size(), nullptr, 0,
                                  static_cast<mz_uint>(level), 0, 0)) {
        if (error) {
            *error = QStringLiteral("cannot add %1: %2").arg(name, zipError(m->zip));
        }
        return false;
    }
    return true;
}

bool ZipWriter::finish(QString* error)
{
    if (!m->open) {
        if (error) {
            *error = QStringLiteral("cannot start the archive");
        }
        return false;
    }
    const bool ok = mz_zip_writer_finalize_archive(&m->zip) != 0;
    if (!ok && error) {
        *error = QStringLiteral("cannot finish the archive: %1").arg(zipError(m->zip));
    }
    mz_zip_writer_end(&m->zip);
    m->open = false;
    return ok;
}

struct ZipReader::Impl
{
    QByteArray data;
    mz_zip_archive zip{};
    bool open = false;
};

ZipReader::ZipReader() : m(std::make_unique<Impl>()) {}

ZipReader::~ZipReader()
{
    if (m->open) {
        mz_zip_reader_end(&m->zip);
    }
}

bool ZipReader::open(QByteArray data, QString* error)
{
    if (m->open) {
        mz_zip_reader_end(&m->zip);
        m->open = false;
    }
    m->data = std::move(data);
    m->zip = mz_zip_archive{};
    if (!mz_zip_reader_init_mem(&m->zip, m->data.constData(), static_cast<size_t>(m->data.size()), 0)) {
        if (error) {
            *error = QStringLiteral("not a valid project file (%1)").arg(zipError(m->zip));
        }
        return false;
    }
    m->open = true;
    return true;
}

QStringList ZipReader::entries() const
{
    QStringList out;
    if (!m->open) {
        return out;
    }
    const mz_uint n = mz_zip_reader_get_num_files(&m->zip);
    for (mz_uint i = 0; i < n; ++i) {
        char name[1024];
        mz_zip_reader_get_filename(&m->zip, i, name, sizeof(name));
        out.push_back(QString::fromUtf8(name));
    }
    return out;
}

bool ZipReader::contains(const QString& name) const
{
    return m->open && mz_zip_reader_locate_file(&m->zip, name.toUtf8().constData(), nullptr, 0) >= 0;
}

std::optional<std::vector<char>> ZipReader::read(const QString& name, QString* error) const
{
    if (!m->open) {
        return std::nullopt;
    }
    const int index = mz_zip_reader_locate_file(&m->zip, name.toUtf8().constData(), nullptr, 0);
    if (index < 0) {
        if (error) {
            *error = QStringLiteral("%1 is missing from the project file").arg(name);
        }
        return std::nullopt;
    }
    mz_zip_archive_file_stat stat{};
    if (!mz_zip_reader_file_stat(&m->zip, static_cast<mz_uint>(index), &stat)) {
        if (error) {
            *error = QStringLiteral("cannot read %1: %2").arg(name, zipError(m->zip));
        }
        return std::nullopt;
    }
    std::vector<char> out(static_cast<std::size_t>(stat.m_uncomp_size));
    if (!mz_zip_reader_extract_to_mem(&m->zip, static_cast<mz_uint>(index), out.data(), out.size(), 0)) {
        if (error) {
            *error = QStringLiteral("cannot read %1: %2").arg(name, zipError(m->zip));
        }
        return std::nullopt;
    }
    return out;
}

} // namespace resintinker::project
