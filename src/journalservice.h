#pragma once

#include <QDateTime>
#include <QNetworkAccessManager>
#include <QObject>
#include <QPointer>
#include <QVariantList>
#include <QVariantMap>

class QNetworkReply;

// Gathers journal entry metadata: offline astronomical moon phase, saved
// places from places.json, geocoding via OpenStreetMap Nominatim (with rate
// limiting), optional IP geolocation, and weather via Open-Meteo. Also builds,
// parses, and non-destructively upserts SCHEMA.md-compliant YAML front matter.
class JournalService : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(QString busyLabel READ busyLabel NOTIFY busyChanged)
    Q_PROPERTY(QString lastError READ lastError NOTIFY resultChanged)
    Q_PROPERTY(QVariantList savedPlaces READ savedPlaces NOTIFY placesChanged)
    Q_PROPERTY(QVariantMap currentLocation READ currentLocation NOTIFY resultChanged)
    Q_PROPERTY(QVariantMap currentWeather READ currentWeather NOTIFY resultChanged)
    Q_PROPERTY(QVariantMap currentMoon READ currentMoon NOTIFY resultChanged)

public:
    struct MoonInfo {
        QString phase;
        int illuminationPct = 0;
        double ageDays = 0.0;
    };

    explicit JournalService(QObject *parent = nullptr);
    ~JournalService() override;

    bool busy() const { return m_busy; }
    QString busyLabel() const { return m_busyLabel; }
    QString lastError() const { return m_lastError; }
    QVariantList savedPlaces() const { return m_savedPlaces; }
    QVariantMap currentLocation() const { return m_currentLocation; }
    QVariantMap currentWeather() const { return m_currentWeather; }
    QVariantMap currentMoon() const { return m_currentMoon; }

    Q_INVOKABLE void loadPlacesForRepo(const QString &repoRoot);
    Q_INVOKABLE QVariantMap defaultSavedPlace() const;
    Q_INVOKABLE bool selectSavedPlace(const QString &keyOrQuery);
    Q_INVOKABLE void setManualLocation(const QVariantMap &location);
    Q_INVOKABLE void setManualWeather(const QVariantMap &weather);
    Q_INVOKABLE void setManualMoon(const QVariantMap &moon);
    Q_INVOKABLE void refreshMoon(const QDateTime &timestamp = QDateTime::currentDateTime());
    Q_INVOKABLE void lookupPlace(const QString &query);
    Q_INVOKABLE void detectLocationByIp();
    Q_INVOKABLE void fetchWeatherForCurrentLocation();
    Q_INVOKABLE void fetchWeather(double latitude, double longitude);
    Q_INVOKABLE void clearError();

    // Pure helpers (unit-tested without network).
    static MoonInfo calculateMoonPhase(const QDateTime &timestamp);
    static QVariantMap moonInfoToMap(const MoonInfo &info);
    static QString wmoConditionName(int code);
    static QString normalizePlaceText(const QString &text);
    static QVariantList parsePlacesJson(const QByteArray &jsonBytes);
    static QVariantMap parseOpenMeteoCurrent(const QByteArray &jsonBytes);
    static QVariantMap parseNominatimSearch(const QByteArray &jsonBytes, const QString &query);
    static QVariantMap parseIpLocation(const QByteArray &jsonBytes);

    // YAML front matter utilities (unique keys per SCHEMA.md).
    static bool splitFrontMatter(const QString &markdown, QString *outFrontMatter, QString *outBody);
    static QVariantMap parseFrontMatterSummary(const QString &markdown);
    static QString buildFrontMatter(const QVariantMap &meta);
    static QString upsertFrontMatter(const QString &markdown, const QVariantMap &meta);
    static QString defaultTimezoneName();

signals:
    void busyChanged();
    void placesChanged();
    void resultChanged();
    void locationUpdated(const QVariantMap &location);
    void weatherUpdated(const QVariantMap &weather);
    void statusNotice(const QString &message, bool isError);

private:
    void setBusy(bool busy, const QString &label = {});
    void setError(const QString &message);
    void cancelActiveReply();
    static QString yamlQuoteIfNeeded(const QString &value);

    QNetworkAccessManager m_nam;
    QPointer<QNetworkReply> m_activeReply;
    bool m_busy = false;
    QString m_busyLabel;
    QString m_lastError;
    QVariantList m_savedPlaces;
    QVariantMap m_currentLocation;
    QVariantMap m_currentWeather;
    QVariantMap m_currentMoon;
    qint64 m_lastNominatimMs = 0;
};
