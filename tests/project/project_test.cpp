#include "resintinker/project/project.hpp"
#include "resintinker/project/zip.hpp"

#include <QBuffer>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <gtest/gtest.h>

using namespace resintinker;
using namespace resintinker::project;

namespace {
std::vector<char> bytesOf(const std::string& s)
{
    return {s.begin(), s.end()};
}

ProjectDoc sampleDoc()
{
    ProjectDoc doc;
    doc.appVersion = QStringLiteral("test");
    doc.sources.push_back({QStringLiteral("m1"),
                           false,
                           QStringLiteral("models/a.stl"),
                           QStringLiteral("/abs/a.stl"),
                           {},
                           QStringLiteral("aa11"),
                           100,
                           QStringLiteral("stl")});
    doc.sources.push_back({QStringLiteral("m2"),
                           true,
                           {},
                           {},
                           embeddedEntry(QStringLiteral("bb22"), QStringLiteral("stl")),
                           QStringLiteral("bb22"),
                           5,
                           QStringLiteral("stl")});
    core::Placement p;
    p.unit = core::ModelUnit::Inch;
    p.base.m[0][1] = 0.25;
    p.rotationDeg = {10, 20, 30};
    p.scale = {1.5, 2, 0.5};
    p.position = {-12.5, 7.25};
    p.elevation = 3;
    p.keepOnPlate = false;
    doc.models.push_back({QStringLiteral("m1"), QStringLiteral("a.stl"), p, {}, {}});
    doc.models.push_back({QStringLiteral("m2"), QStringLiteral("b.stl"), core::Placement{}, {}, {}});
    const core::PrinterProfile printer = core::photonMono4K();
    doc.printer = {QStringLiteral("builtin:mono4k"), QString::fromStdString(printer.name),
                   printerChecksum(printer), printerValues(printer)};
    core::ResinProfile resin = core::genericMono4KResin();
    const QString stored = resinChecksum(resin);
    resin.normalExposureS = 3.1;
    doc.resin = {QStringLiteral("builtin:generic"), QString::fromStdString(resin.name), resinChecksum(resin),
                 resinValues(resin)};
    doc.resinStoredChecksum = stored;
    doc.camera = QJsonObject{{QStringLiteral("distance"), 120.0}};
    return doc;
}
} // namespace

TEST(Zip, WritesAndReadsEntries)
{
    QByteArray archive;
    QBuffer buffer(&archive);
    ASSERT_TRUE(buffer.open(QIODevice::WriteOnly));
    ZipWriter w(&buffer);
    QString error;
    const auto a = bytesOf(std::string(100000, 'x'));
    const auto b = bytesOf("hello");
    ASSERT_TRUE(w.add(QStringLiteral("a.bin"), a, 1, &error)) << error.toStdString();
    ASSERT_TRUE(w.add(QStringLiteral("dir/b.txt"), b, 6, &error));
    ASSERT_TRUE(w.finish(&error));
    buffer.close();
    EXPECT_LT(archive.size(), 2000); // compressed

    ZipReader r;
    ASSERT_TRUE(r.open(archive, &error)) << error.toStdString();
    EXPECT_EQ(r.entries(), (QStringList{QStringLiteral("a.bin"), QStringLiteral("dir/b.txt")}));
    EXPECT_EQ(r.read(QStringLiteral("a.bin"), &error), a);
    EXPECT_EQ(r.read(QStringLiteral("dir/b.txt"), &error), b);
    EXPECT_FALSE(r.read(QStringLiteral("missing"), &error));
    EXPECT_TRUE(error.contains(QStringLiteral("missing")));
}

TEST(Zip, RejectsGarbageAndTruncatedArchives)
{
    ZipReader r;
    QString error;
    EXPECT_FALSE(r.open(QByteArray("definitely not a zip file"), &error));
    EXPECT_FALSE(error.isEmpty());

    QByteArray archive;
    QBuffer buffer(&archive);
    ASSERT_TRUE(buffer.open(QIODevice::WriteOnly));
    ZipWriter w(&buffer);
    ASSERT_TRUE(w.add(QStringLiteral("a"), bytesOf(std::string(5000, 'a')), 1, &error));
    ASSERT_TRUE(w.finish(&error));
    EXPECT_FALSE(r.open(archive.left(archive.size() / 2), &error));
}

TEST(Project, JsonRoundTrip)
{
    const ProjectDoc doc = sampleDoc();
    ProjectDoc back;
    QString error;
    ASSERT_TRUE(fromJson(toJson(doc), back, &error)) << error.toStdString();
    ASSERT_EQ(back.sources.size(), 2u);
    EXPECT_EQ(back.sources[0].relative, QStringLiteral("models/a.stl"));
    EXPECT_FALSE(back.sources[0].embedded);
    EXPECT_TRUE(back.sources[1].embedded);
    EXPECT_EQ(back.sources[1].entry, QStringLiteral("models/bb22.stl"));
    ASSERT_EQ(back.models.size(), 2u);
    EXPECT_EQ(back.models[0].placement, doc.models[0].placement);
    EXPECT_EQ(back.models[1].placement, doc.models[1].placement);
    EXPECT_EQ(back.printer.checksum, doc.printer.checksum);
    EXPECT_EQ(back.resin.values, doc.resin.values);
    EXPECT_EQ(back.resinStoredChecksum, doc.resinStoredChecksum);
    EXPECT_EQ(back.camera, doc.camera);

    core::ResinProfile resin;
    ASSERT_TRUE(resinFromValues(back.resin.values, resin));
    EXPECT_DOUBLE_EQ(resin.normalExposureS, 3.1);
    EXPECT_EQ(resinChecksum(resin), back.resin.checksum);
}

TEST(Project, RefusesNewerFormatAndOtherFiles)
{
    QJsonObject o = QJsonDocument::fromJson(toJson(sampleDoc())).object();
    o.insert(QStringLiteral("version"), kFormatVersion + 1);
    ProjectDoc doc;
    QString error;
    EXPECT_FALSE(fromJson(QJsonDocument(o).toJson(), doc, &error));
    EXPECT_TRUE(error.contains(QString::number(kFormatVersion + 1))) << error.toStdString();

    EXPECT_FALSE(fromJson(QByteArray("{\"format\":\"something-else\",\"version\":1}"), doc, &error));
    EXPECT_FALSE(fromJson(QByteArray("[1,2"), doc, &error));
}

TEST(Project, OpensResinForgeProjects)
{
    // Projects saved before the rename name their format "resinforge-project".
    QJsonObject o = QJsonDocument::fromJson(toJson(sampleDoc())).object();
    EXPECT_EQ(o.value(QStringLiteral("format")).toString(), QStringLiteral("resintinker-project"));
    o.insert(QStringLiteral("format"), QStringLiteral("resinforge-project"));
    ProjectDoc doc;
    QString error;
    ASSERT_TRUE(fromJson(QJsonDocument(o).toJson(), doc, &error)) << error.toStdString();
    EXPECT_EQ(doc.models.size(), sampleDoc().models.size());
    // Saved again, it is a ResinTinker project.
    EXPECT_EQ(QJsonDocument::fromJson(toJson(doc)).object().value(QStringLiteral("format")).toString(),
              QStringLiteral("resintinker-project"));
}

TEST(Project, UnknownKeysAreIgnored)
{
    QJsonObject o = QJsonDocument::fromJson(toJson(sampleDoc())).object();
    o.insert(QStringLiteral("supportsFromTheFuture"), QJsonObject{{QStringLiteral("x"), 1}});
    ProjectDoc doc;
    QString error;
    EXPECT_TRUE(fromJson(QJsonDocument(o).toJson(), doc, &error)) << error.toStdString();
    EXPECT_EQ(doc.models.size(), 2u);
}

TEST(Project, ContainerStoresEmbeddedFilesOnce)
{
    ProjectDoc doc = sampleDoc();
    auto bytes = std::make_shared<const std::vector<char>>(bytesOf(std::string(20000, 's')));
    const QString entry = embeddedEntry(sha256Hex(*bytes), QStringLiteral("stl"));
    doc.sources[1].entry = entry;
    QByteArray archive;
    QBuffer buffer(&archive);
    ASSERT_TRUE(buffer.open(QIODevice::WriteOnly));
    QString error;
    std::atomic<qint64> done{0};
    ASSERT_TRUE(
        writeContainer(&buffer, doc, {{entry, bytes}, {entry, bytes}, {entry, bytes}}, &error, {}, &done))
        << error.toStdString();
    EXPECT_EQ(done.load(), 20000);

    ZipReader zip;
    ASSERT_TRUE(zip.open(archive, &error));
    EXPECT_EQ(zip.entries().size(), 2); // project.json + one model

    Container c;
    ASSERT_TRUE(c.open(archive, &error)) << error.toStdString();
    EXPECT_EQ(c.doc().models.size(), 2u);
    EXPECT_EQ(c.read(entry, &error), *bytes);
}

TEST(Project, CancelStopsWriting)
{
    std::stop_source stop;
    stop.request_stop();
    QByteArray archive;
    QBuffer buffer(&archive);
    ASSERT_TRUE(buffer.open(QIODevice::WriteOnly));
    QString error;
    auto bytes = std::make_shared<const std::vector<char>>(bytesOf("abc"));
    EXPECT_FALSE(writeContainer(&buffer, sampleDoc(), {{QStringLiteral("models/x.stl"), bytes}}, &error,
                                stop.get_token()));
    EXPECT_EQ(error, QStringLiteral("cancelled"));
}

TEST(Project, ChecksumsIgnoreNamesAndNotes)
{
    core::PrinterProfile p = core::photonMono4K();
    const QString base = printerChecksum(p);
    p.name = "Renamed";
    p.notes = "notes";
    p.vendor = "x";
    EXPECT_EQ(printerChecksum(p), base);
    p.formatVersion = 516; // a set file version counts; the default (0) leaves old checksums as they were
    EXPECT_NE(printerChecksum(p), base);
    p.formatVersion = 0;
    EXPECT_EQ(printerChecksum(p), base);
    p.buildHeightMm += 1;
    EXPECT_NE(printerChecksum(p), base);

    core::ResinProfile r = core::genericMono4KResin();
    const QString rb = resinChecksum(r);
    r.name = "Other";
    r.bestFor = {"Something"};
    r.colour = "#ff0000";
    EXPECT_EQ(resinChecksum(r), rb);
    r.bottomExposureS = 40;
    EXPECT_NE(resinChecksum(r), rb);
}

TEST(Project, DiffListsChangedFields)
{
    core::ResinProfile a = core::genericMono4KResin();
    core::ResinProfile b = a;
    b.bottomExposureS = 40;
    b.name = "renamed";
    const auto d = resinDiff(a, b);
    ASSERT_EQ(d.size(), 1u);
    EXPECT_EQ(d[0].projectValue, QStringLiteral("35"));
    EXPECT_EQ(d[0].localValue, QStringLiteral("40"));

    core::PrinterProfile p = core::photonMono4K();
    core::PrinterProfile q = p;
    q.mirrorX = !p.mirrorX;
    q.buildHeightMm = 200;
    EXPECT_EQ(printerDiff(p, q).size(), 2u);
    EXPECT_TRUE(printerDiff(p, p).empty());
    q = p;
    q.formatVersion = 515;
    const auto v = printerDiff(p, q);
    ASSERT_EQ(v.size(), 1u);
    EXPECT_EQ(v[0].field, QStringLiteral("file version"));
    EXPECT_EQ(v[0].projectValue, QStringLiteral("default"));
    EXPECT_EQ(v[0].localValue, QStringLiteral("515"));
    core::PrinterProfile back;
    q.outputFormat = "pwma";
    ASSERT_TRUE(printerFromValues(printerValues(q), back));
    EXPECT_EQ(back.formatVersion, 515u);
}

TEST(Project, Sha256KnownVector)
{
    const std::string abc = "abc";
    EXPECT_EQ(sha256Hex(std::span<const char>(abc.data(), abc.size())),
              QStringLiteral("ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"));
}

TEST(Project, LinkedResolutionPrefersRelativePath)
{
    QTemporaryDir tmp;
    ASSERT_TRUE(tmp.isValid());
    const QString dir = tmp.path();
    ASSERT_TRUE(QDir(dir).mkpath(QStringLiteral("proj/models")));
    ASSERT_TRUE(QDir(dir).mkpath(QStringLiteral("elsewhere")));
    auto touch = [](const QString& path) {
        QFile f(path);
        return f.open(QIODevice::WriteOnly) && f.write("x") == 1;
    };
    const QString rel = dir + QStringLiteral("/proj/models/a.stl");
    const QString abs = dir + QStringLiteral("/elsewhere/a.stl");
    ASSERT_TRUE(touch(rel));
    ASSERT_TRUE(touch(abs));
    SourceRecord s;
    s.relative = relativePath(dir + QStringLiteral("/proj"), rel);
    EXPECT_EQ(s.relative, QStringLiteral("models/a.stl"));
    s.absolute = abs;
    EXPECT_EQ(resolveLinked(s, dir + QStringLiteral("/proj")), rel);
    QFile::remove(rel);
    EXPECT_EQ(resolveLinked(s, dir + QStringLiteral("/proj")), abs);
    QFile::remove(abs);
    EXPECT_TRUE(resolveLinked(s, dir + QStringLiteral("/proj")).isEmpty());
}

TEST(Project, SupportsRoundTrip)
{
    project::ProjectDoc doc;
    project::SourceRecord src;
    src.key = QStringLiteral("m1");
    src.relative = QStringLiteral("a.stl");
    src.absolute = QStringLiteral("/tmp/a.stl");
    src.sha256 = QStringLiteral("00");
    src.extension = QStringLiteral("stl");
    doc.sources.push_back(src);
    auto set = std::make_shared<core::SupportSet>();
    for (int i = 0; i < 300; ++i) {
        core::Support s;
        s.id = set->nextId++;
        s.kind = i % 10 == 0 ? core::SupportKind::Bridge : core::SupportKind::Column;
        s.a = {{i * 0.1, -i * 0.2, 1.5}, {0, 0.3, -1}};
        s.b = s.kind == core::SupportKind::Bridge ? core::SupportTip{{1, 2, 3}, {0, 0, -1}}
                                                  : core::SupportTip{};
        s.params = core::lightSupports().params;
        s.params.tipLength = 1.0 + i * 0.001;
        if (s.kind == core::SupportKind::Column && i % 3 == 0) { // dragged tip: explicit trunk top
            s.trunkTop = core::Vec3d{i * 0.1 + 0.5, -i * 0.2, 0.5};
        }
        if (s.kind == core::SupportKind::Column && i % 4 == 1) { // tree
            s.branches.push_back({{{i * 0.1 + 3, -i * 0.2, 2.0}, {0.4, 0, -1}}, 2.5});
            s.branches.push_back({{{i * 0.1 - 3, -i * 0.2, 2.2}, {-0.4, 0, -1}}, 3.25});
        }
        set->supports.push_back(s);
    }
    set->changedAfterSupports = true;
    project::ModelRecord m;
    m.source = QStringLiteral("m1");
    m.name = QStringLiteral("a.stl");
    m.supports = set;
    doc.models.push_back(m);
    doc.supportPlate.raftMerged = false;
    doc.supportPlate.lift = 7.5;
    doc.supportPlate.raft = false;
    doc.supportPlate.raftChamfer = -0.75; // undercut
    set->supports[1].params.braceMaxLinks = 5;
    set->supports[1].params.braceDiameter = 0.9;

    project::ProjectDoc back;
    QString error;
    ASSERT_TRUE(project::fromJson(project::toJson(doc), back, &error)) << error.toStdString();
    ASSERT_TRUE(back.models[0].supports);
    EXPECT_EQ(*back.models[0].supports, *set);
    EXPECT_EQ(back.supportPlate, doc.supportPlate);

    // Supports saved before bracing existed: no braces, the other values kept.
    {
        QByteArray old = project::toJson(doc);
        for (const char* key : {"braceDiameter", "braceMaxDistance", "braceMaxUnbraced", "braceMaxLinks"}) {
            old.replace(QByteArray("\"") + key + "\"", QByteArray("\"x") + key + "\"");
        }
        project::ProjectDoc oldBack;
        ASSERT_TRUE(project::fromJson(old, oldBack, &error)) << error.toStdString();
        const auto& loaded = oldBack.models[0].supports->supports;
        EXPECT_EQ(loaded[1].params.braceMaxLinks, 0.0);
        EXPECT_EQ(loaded[2].params.braceMaxLinks, 0.0);
        EXPECT_EQ(loaded[2].params.tipLength, set->supports[2].params.tipLength);
    }

    // Old projects without supports: defaults.
    project::ProjectDoc plain;
    plain.sources = doc.sources;
    plain.models.push_back({QStringLiteral("m1"), QStringLiteral("a.stl"), {}, {}, {}});
    QByteArray json = project::toJson(plain);
    json.replace("\"supportPlate\"", "\"ignoredPlate\"");
    ASSERT_TRUE(project::fromJson(json, back, &error));
    EXPECT_FALSE(back.models[0].supports);
    EXPECT_EQ(back.supportPlate, core::SupportPlate{});
}

TEST(Project, HollowRoundTrip)
{
    project::ProjectDoc doc;
    project::SourceRecord src;
    src.key = QStringLiteral("m1");
    src.relative = QStringLiteral("a.stl");
    src.absolute = QStringLiteral("/tmp/a.stl");
    src.sha256 = QStringLiteral("00");
    src.extension = QStringLiteral("stl");
    doc.sources.push_back(src);
    auto state = std::make_shared<core::HollowState>();
    state->enabled = true;
    state->wall = 2.4;
    for (int i = 0; i < 3; ++i) {
        core::DrainHole h;
        h.id = state->nextId++;
        h.at = {{i * 1.5, -2.0, 0.25}, {0.1, 0, -1}};
        h.diameter = 2.0 + i;
        h.depth = 3.5;
        if (i == 1) {
            h.channels.push_back({{10, 0, 1}, {1, 0, 0}});
        }
        if (i == 2) {
            h.axis = core::Vec3d{0.3, 0, -0.9}; // tilted
            h.through = true;
            h.offset = -1.25;
        }
        state->holes.push_back(h);
    }
    state->infill.enabled = true;
    state->infill.cellMm = 10.0;
    state->infill.strutMm = 1.5;
    state->infill.braces = false;
    project::ModelRecord m;
    m.source = QStringLiteral("m1");
    m.name = QStringLiteral("a.stl");
    m.hollow = state;
    doc.models.push_back(m);
    project::ProjectDoc back;
    QString error;
    ASSERT_TRUE(project::fromJson(project::toJson(doc), back, &error)) << error.toStdString();
    ASSERT_TRUE(back.models[0].hollow);
    EXPECT_EQ(*back.models[0].hollow, *state);

    // Invalid values are rejected; projects without the key open solid.
    QByteArray json = project::toJson(doc);
    json.replace("\"wall\": 2.4", "\"wall\": 40");
    EXPECT_FALSE(project::fromJson(json, back, &error));
    json = project::toJson(doc);
    json.replace("\"cell\": 10", "\"cell\": 1");
    EXPECT_FALSE(project::fromJson(json, back, &error));
    json = project::toJson(doc);
    json.replace("\"offset\": -1.25", "\"offset\": -12");
    EXPECT_FALSE(project::fromJson(json, back, &error));
    // Without the keys a hole opens as Manual with no offset.
    json = project::toJson(doc);
    json.replace("\"through\": true", "\"through\": false");
    json.replace("\"offset\": -1.25", "\"offset\": 0");
    ASSERT_TRUE(project::fromJson(json, back, &error)) << error.toStdString();
    EXPECT_FALSE(back.models[0].hollow->holes[2].through);
    EXPECT_DOUBLE_EQ(back.models[0].hollow->holes[2].offset, 0.0);
    // Projects saved before the infill existed open with Infill off and the defaults.
    QJsonDocument jd = QJsonDocument::fromJson(project::toJson(doc));
    QJsonObject root = jd.object();
    QJsonArray models = root.value(QStringLiteral("models")).toArray();
    QJsonObject mo = models[0].toObject();
    QJsonObject ho = mo.value(QStringLiteral("hollow")).toObject();
    ho.remove(QStringLiteral("infill"));
    mo.insert(QStringLiteral("hollow"), ho);
    models[0] = mo;
    root.insert(QStringLiteral("models"), models);
    ASSERT_TRUE(project::fromJson(QJsonDocument(root).toJson(), back, &error)) << error.toStdString();
    ASSERT_TRUE(back.models[0].hollow);
    EXPECT_EQ(back.models[0].hollow->infill, core::InfillSettings{});
    EXPECT_EQ(back.models[0].hollow->holes.size(), 3u);
    doc.models[0].hollow.reset();
    ASSERT_TRUE(project::fromJson(project::toJson(doc), back, &error));
    EXPECT_FALSE(back.models[0].hollow);
}

TEST(Project, SummaryAndThumbnailRoundTrip)
{
    ProjectDoc doc = sampleDoc();
    doc.summary = {2, QStringLiteral("Anycubic Photon Mono 4K"), QStringLiteral("Standard"), 9780.5, 1200};
    auto png = std::make_shared<const std::vector<char>>(bytesOf(std::string("\x89PNG fake", 9)));
    QByteArray archive;
    QBuffer buffer(&archive);
    ASSERT_TRUE(buffer.open(QIODevice::WriteOnly));
    QString error;
    ASSERT_TRUE(writeContainer(&buffer, doc, {{QString::fromLatin1(kThumbnailEntry), png}}, &error))
        << error.toStdString();
    Container c;
    ASSERT_TRUE(c.open(archive, &error)) << error.toStdString();
    EXPECT_EQ(c.doc().summary, doc.summary);
    EXPECT_EQ(c.read(QString::fromLatin1(kThumbnailEntry), &error), *png);

    // Without a slice the print values are left out; an old project has no summary at all.
    doc.summary.printSeconds = -1;
    ProjectDoc back;
    ASSERT_TRUE(fromJson(toJson(doc), back, &error));
    EXPECT_EQ(back.summary.layers, -1);
    EXPECT_EQ(back.summary.models, 2);
    QJsonObject root = QJsonDocument::fromJson(toJson(doc)).object();
    root.remove(QStringLiteral("summary"));
    ASSERT_TRUE(fromJson(QJsonDocument(root).toJson(), back, &error));
    EXPECT_EQ(back.summary, ProjectSummary{});
}
