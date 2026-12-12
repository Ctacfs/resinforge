#pragma once

#include "resintinker/core/resin.hpp"
#include "resintinker/settings/resinprofilestore.hpp"

#include <QObject>
#include <QTimer>
#include <QUrl>
#include <QVariant>
#include <QtQml/qqmlregistration.h>

class QQmlEngine;
class QJSEngine;
class PrinterController;
class Preferences;

// Resin profiles for QML (singleton `Resins`): the ordered list (best for the current printer first), the
// current resin, and on-the-fly edits. The session uses effective() = stored profile + pending edits;
// pending edits live in the settings file (per profile) until Save, Save as or Reset.
// Created in main(); not default-constructible so QML uses this instance.
class ResinController : public QObject
{
    Q_OBJECT
    QML_NAMED_ELEMENT(Resins)
    QML_SINGLETON
    Q_PROPERTY(QVariantList profiles READ profiles NOTIFY profilesChanged)
    Q_PROPERTY(QString currentId READ currentId NOTIFY currentChanged)
    Q_PROPERTY(QString currentName READ currentName NOTIFY currentChanged)
    Q_PROPERTY(bool currentBuiltin READ currentBuiltin NOTIFY currentChanged)
    Q_PROPERTY(bool tunedForPrinter READ tunedForPrinter NOTIFY profilesChanged)
    Q_PROPERTY(QVariantMap values READ values NOTIFY valuesChanged)
    Q_PROPERTY(QStringList modifiedFields READ modifiedFields NOTIFY valuesChanged)
    Q_PROPERTY(bool modified READ modified NOTIFY valuesChanged)
    Q_PROPERTY(QVariantMap fieldErrors READ fieldErrors NOTIFY valuesChanged)
    Q_PROPERTY(QStringList warnings READ warnings NOTIFY profilesChanged)

public:
    ResinController(const QString& directory, PrinterController* printers, Preferences* prefs,
                    QObject* parent = nullptr);
    ~ResinController() override;

    static ResinController* instance();
    static ResinController* create(QQmlEngine*, QJSEngine*);

    // What slicing uses.
    const resintinker::core::ResinProfile& effective() const { return m_effective; }

    QVariantList profiles() const;
    QString currentId() const { return m_currentId; }
    QString currentName() const;
    bool currentBuiltin() const;
    bool tunedForPrinter() const;
    QVariantMap values() const;
    QStringList modifiedFields() const { return m_pending.keys(); }
    bool modified() const { return !m_pending.isEmpty(); }
    QVariantMap fieldErrors() const { return m_fieldErrors; }
    QStringList warnings() const { return m_store.warnings(); }
    const resintinker::settings::ResinProfileStore& store() const { return m_store; }
    // The stored values of the current resin (without pending edits).
    const resintinker::core::ResinProfile& stored() const;

    // Pending edits of the current resin are kept (in the settings file) when switching.
    Q_INVOKABLE void select(const QString& id);
    // Applies one field for the session; refused (with fieldErrors[key]) if invalid. Returns ok.
    Q_INVOKABLE bool setField(const QString& key, const QVariant& value);
    Q_INVOKABLE void resetField(const QString& key);
    Q_INVOKABLE void reset();       // drop all pending edits
    Q_INVOKABLE QVariantMap save(); // pending -> current user profile
    Q_INVOKABLE QVariantMap saveAs(const QString& name);
    Q_INVOKABLE QVariantMap remove(const QString& id);
    Q_INVOKABLE QVariantMap importPrusa(const QUrl& file);
    Q_INVOKABLE QVariantMap exportPrusa(const QUrl& file) const; // the effective values of the current resin
    Q_INVOKABLE void reload();
    Q_INVOKABLE QString fileOf(const QString& id) const;

signals:
    void profilesChanged();
    void currentChanged();
    void valuesChanged();

private:
    void setCurrent(const QString& id);
    void loadPending();
    void storePending() const;
    void recompute();
    static bool apply(resintinker::core::ResinProfile& p, const QString& key, const QVariant& value);
    static QVariant read(const resintinker::core::ResinProfile& p, const QString& key);
    QVariantMap result(const resintinker::settings::StoreResult& r) const;

    resintinker::settings::ResinProfileStore m_store;
    PrinterController* m_printers;
    Preferences* m_prefs;
    QString m_currentId;
    QVariantMap m_pending; // key -> value
    QVariantMap m_fieldErrors;
    resintinker::core::ResinProfile m_effective;
};
