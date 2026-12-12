#pragma once

#include "resintinker/core/printer.hpp"
#include "resintinker/settings/printerprofilestore.hpp"

#include <QObject>
#include <QUrl>
#include <QVariant>
#include <QtQml/qqmlregistration.h>
#include <functional>

class QQmlEngine;
class QJSEngine;

// Printer profiles for QML (singleton `Printers`): the list, the current printer, and the manager's
// operations. Created in main(); not default-constructible so QML uses this instance.
class PrinterController : public QObject
{
    Q_OBJECT
    QML_NAMED_ELEMENT(Printers)
    QML_SINGLETON
    Q_PROPERTY(QVariantList profiles READ profiles NOTIFY profilesChanged)
    Q_PROPERTY(QString currentId READ currentId NOTIFY currentChanged)
    Q_PROPERTY(QString currentName READ currentName NOTIFY currentChanged)
    Q_PROPERTY(QStringList warnings READ warnings NOTIFY profilesChanged)
    Q_PROPERTY(QStringList outputFormats READ outputFormats CONSTANT)
    // Registered formats: [{id, label ("pwmb — Photon Mono X 6K / Photon M3 Plus"), versions, defaultVersion,
    // experimental}].
    Q_PROPERTY(QVariantList formatInfos READ formatInfos CONSTANT)
    Q_PROPERTY(QString directory READ directory CONSTANT)
    // Resin options the current printer does not support (resin field keys).
    Q_PROPERTY(QStringList unsupported READ unsupported NOTIFY currentChanged)
    // All resin options for the manager's checklist: [{key, label}].
    Q_PROPERTY(QVariantList resinOptions READ resinOptions CONSTANT)

public:
    using PersistFn = std::function<void(const QString&)>;
    PrinterController(const QString& directory, const QString& rememberedId, PersistFn persist,
                      QObject* parent = nullptr);
    ~PrinterController() override;

    static PrinterController* instance();
    static PrinterController* create(QQmlEngine*, QJSEngine*);

    const resintinker::core::PrinterProfile& current() const;
    QVariantList profiles() const;
    QString currentId() const { return m_currentId; }
    QString currentName() const { return QString::fromStdString(current().name); }
    QStringList warnings() const { return m_store.warnings(); }
    QStringList outputFormats() const;
    QVariantList formatInfos() const;
    // Whether the built-in profile with this id is untested on the printer (false for user profiles).
    static bool isExperimental(const QString& id);
    QString directory() const { return m_store.directory(); }
    QStringList unsupported() const;
    QVariantList resinOptions() const;
    // Tooltip for an unsupported option of the current printer ("" when supported).
    Q_INVOKABLE QString unsupportedHint(const QString& key) const;
    const resintinker::settings::PrinterProfileStore& store() const { return m_store; }
    // Adds `profile` as a user profile (project import); returns its id or an empty string.
    QString importProfile(const resintinker::core::PrinterProfile& profile);

    Q_INVOKABLE void select(const QString& id);
    Q_INVOKABLE QVariantMap profile(const QString& id) const; // fields + builtin flag
    // Result maps: {ok, id, error, fieldErrors: {field: message}}.
    Q_INVOKABLE QVariantMap save(const QString& id, const QVariantMap& fields);
    Q_INVOKABLE QVariantMap duplicate(const QString& id);
    Q_INVOKABLE QVariantMap createNew();
    Q_INVOKABLE QVariantMap remove(const QString& id);
    Q_INVOKABLE void reload();
    // {ok, ids, error, report}
    Q_INVOKABLE QVariantMap importPrusa(const QUrl& file);
    Q_INVOKABLE QVariantMap exportPrusa(const QString& id, const QUrl& file) const;

signals:
    void profilesChanged();
    void currentChanged();
    // The current printer's dimensions (or any field) changed: by switching or by saving it.
    void printerChanged();

private:
    void setCurrent(const QString& id, bool persist);
    static QVariantMap toMap(const resintinker::settings::PrinterEntry& e);
    static resintinker::core::PrinterProfile fromMap(const QVariantMap& m,
                                                    resintinker::core::PrinterProfile base);
    static QVariantMap result(const resintinker::settings::StoreResult& r);

    resintinker::settings::PrinterProfileStore m_store;
    QString m_currentId;
    resintinker::core::PrinterProfile m_current;
    PersistFn m_persist;
};
