#include "journalservice.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRegularExpression>
#include <QTimeZone>
#include <QUrl>
#include <QUrlQuery>
#include <cmath>

namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr double kSynodicMonthDays = 29.53058867;
const char *kUserAgent = "PipMark/0.1 (Omarchy desktop journal; https://github.com/linuxg33k76/pipmark)";

// Reference astronomical new moon: 2000-01-06 18:14:00 UTC.
QDateTime referenceNewMoonUtc() {
    return QDateTime(QDate(2000, 1, 6), QTime(18, 14, 0), QTimeZone::utc());
}

QString firstNonEmpty(const QJsonObject &obj, std::initializer_list<const char *> keys) {
    for (const char *k : keys) {
        const QString v = obj.value(QLatin1String(k)).toString().trimmed();
        if (!v.isEmpty())
            return v;
    }
    return {};
}

bool looksNumericOrBool(const QString &s) {
    if (s.isEmpty())
        return false;
    const QString lower = s.toLower();
    if (lower == QStringLiteral("true") || lower == QStringLiteral("false")
        || lower == QStringLiteral("null") || lower == QStringLiteral("~"))
        return true;
    bool ok = false;
    s.toDouble(&ok);
    return ok;
}

QString unquoteYamlScalar(const QString &raw) {
    QString s = raw.trimmed();
    if (s.size() >= 2 && s.startsWith('"') && s.endsWith('"')) {
        s = s.mid(1, s.size() - 2);
        s.replace(QStringLiteral("\\\""), QStringLiteral("\""));
        s.replace(QStringLiteral("\\\\"), QStringLiteral("\\"));
        return s;
    }
    if (s.size() >= 2 && s.startsWith('\'') && s.endsWith('\'')) {
        s = s.mid(1, s.size() - 2);
        s.replace(QStringLiteral("''"), QStringLiteral("'"));
        return s;
    }
    return s;
}

} // namespace

JournalService::JournalService(QObject *parent)
    : QObject(parent) {
    refreshMoon();
}

JournalService::~JournalService() {
    cancelActiveReply();
}

QString JournalService::defaultTimezoneName() {
    const QByteArray id = QTimeZone::systemTimeZoneId();
    return id.isEmpty() ? QStringLiteral("UTC") : QString::fromUtf8(id);
}

QString JournalService::normalizePlaceText(const QString &text) {
    return text.trimmed().toLower().simplified();
}

JournalService::MoonInfo JournalService::calculateMoonPhase(const QDateTime &timestamp) {
    const QDateTime utc = timestamp.isValid() ? timestamp.toUTC() : QDateTime::currentDateTimeUtc();
    const double daysSince = static_cast<double>(referenceNewMoonUtc().msecsTo(utc)) / 86400000.0;
    double age = std::fmod(daysSince, kSynodicMonthDays);
    if (age < 0.0)
        age += kSynodicMonthDays;

    const double fraction = age / kSynodicMonthDays;
    const double illum = 0.5 * (1.0 - std::cos(2.0 * kPi * fraction));
    const int illumPct = qBound(0, static_cast<int>(std::llround(illum * 100.0)), 100);

    // 8 balanced lunar phase buckets matching journal convention.
    const int bucket = static_cast<int>(std::floor((fraction * 8.0) + 0.5)) % 8;
    QString phase;
    switch (bucket) {
    case 0: phase = QStringLiteral("New moon"); break;
    case 1: phase = QStringLiteral("Waxing crescent"); break;
    case 2: phase = QStringLiteral("First quarter"); break;
    case 3: phase = QStringLiteral("Waxing gibbous"); break;
    case 4: phase = QStringLiteral("Full moon"); break;
    case 5: phase = QStringLiteral("Waning gibbous"); break;
    case 6: phase = QStringLiteral("Last quarter"); break;
    default: phase = QStringLiteral("Waning crescent"); break;
    }

    return {phase, illumPct, age};
}

QVariantMap JournalService::moonInfoToMap(const MoonInfo &info) {
    return {
        {QStringLiteral("phase"), info.phase},
        {QStringLiteral("illumination_pct"), info.illuminationPct},
        {QStringLiteral("age_days"), std::round(info.ageDays * 10.0) / 10.0},
    };
}

QString JournalService::wmoConditionName(int code) {
    switch (code) {
    case 0: return QStringLiteral("Clear sky");
    case 1: return QStringLiteral("Mainly clear");
    case 2: return QStringLiteral("Partly cloudy");
    case 3: return QStringLiteral("Overcast");
    case 45: return QStringLiteral("Fog");
    case 48: return QStringLiteral("Depositing rime fog");
    case 51: return QStringLiteral("Light drizzle");
    case 53: return QStringLiteral("Moderate drizzle");
    case 55: return QStringLiteral("Dense drizzle");
    case 56: return QStringLiteral("Light freezing drizzle");
    case 57: return QStringLiteral("Dense freezing drizzle");
    case 61: return QStringLiteral("Slight rain");
    case 63: return QStringLiteral("Moderate rain");
    case 65: return QStringLiteral("Heavy rain");
    case 66: return QStringLiteral("Light freezing rain");
    case 67: return QStringLiteral("Heavy freezing rain");
    case 71: return QStringLiteral("Slight snow fall");
    case 73: return QStringLiteral("Moderate snow fall");
    case 75: return QStringLiteral("Heavy snow fall");
    case 77: return QStringLiteral("Snow grains");
    case 80: return QStringLiteral("Slight rain showers");
    case 81: return QStringLiteral("Moderate rain showers");
    case 82: return QStringLiteral("Violent rain showers");
    case 85: return QStringLiteral("Slight snow showers");
    case 86: return QStringLiteral("Heavy snow showers");
    case 95: return QStringLiteral("Thunderstorm");
    case 96: return QStringLiteral("Thunderstorm with slight hail");
    case 99: return QStringLiteral("Thunderstorm with heavy hail");
    default: return QStringLiteral("Unknown");
    }
}

QVariantList JournalService::parsePlacesJson(const QByteArray &jsonBytes) {
    QVariantList result;
    const QJsonDocument doc = QJsonDocument::fromJson(jsonBytes);
    if (!doc.isObject())
        return result;
    const QJsonObject root = doc.object();
    for (auto it = root.begin(); it != root.end(); ++it) {
        if (!it.value().isObject())
            continue;
        const QJsonObject obj = it.value().toObject();
        if (!obj.contains(QStringLiteral("latitude")) || !obj.contains(QStringLiteral("longitude")))
            continue;
        QStringList aliases;
        for (const QJsonValue &av : obj.value(QStringLiteral("aliases")).toArray()) {
            const QString a = av.toString().trimmed();
            if (!a.isEmpty())
                aliases.append(a);
        }
        result.append(QVariantMap{
            {QStringLiteral("key"), it.key()},
            {QStringLiteral("name"), obj.value(QStringLiteral("name")).toString(it.key())},
            {QStringLiteral("aliases"), aliases},
            {QStringLiteral("address"), obj.value(QStringLiteral("address")).toString()},
            {QStringLiteral("city"), obj.value(QStringLiteral("city")).toString()},
            {QStringLiteral("region"), obj.value(QStringLiteral("region")).toString()},
            {QStringLiteral("country"), obj.value(QStringLiteral("country")).toString()},
            {QStringLiteral("postcode"), obj.value(QStringLiteral("postcode")).toString()},
            {QStringLiteral("latitude"), obj.value(QStringLiteral("latitude")).toDouble()},
            {QStringLiteral("longitude"), obj.value(QStringLiteral("longitude")).toDouble()},
        });
    }
    return result;
}

QVariantMap JournalService::parseOpenMeteoCurrent(const QByteArray &jsonBytes) {
    const QJsonDocument doc = QJsonDocument::fromJson(jsonBytes);
    if (!doc.isObject())
        return {};
    const QJsonObject current = doc.object().value(QStringLiteral("current")).toObject();
    if (current.isEmpty() || !current.contains(QStringLiteral("temperature_2m")))
        return {};
    const int wmoCode = current.value(QStringLiteral("weather_code")).toInt(-1);
    return {
        {QStringLiteral("temperature_f"), std::round(current.value(QStringLiteral("temperature_2m")).toDouble() * 10.0) / 10.0},
        {QStringLiteral("feels_like_f"), std::round(current.value(QStringLiteral("apparent_temperature")).toDouble() * 10.0) / 10.0},
        {QStringLiteral("conditions"), wmoConditionName(wmoCode)},
        {QStringLiteral("wmo_code"), wmoCode},
        {QStringLiteral("humidity_pct"), qRound(current.value(QStringLiteral("relative_humidity_2m")).toDouble())},
        {QStringLiteral("wind_mph"), std::round(current.value(QStringLiteral("wind_speed_10m")).toDouble() * 10.0) / 10.0},
        {QStringLiteral("wind_direction_deg"), qRound(current.value(QStringLiteral("wind_direction_10m")).toDouble())},
        {QStringLiteral("weather_provider"), QStringLiteral("open-meteo")},
    };
}

QVariantMap JournalService::parseNominatimSearch(const QByteArray &jsonBytes, const QString &query) {
    const QJsonDocument doc = QJsonDocument::fromJson(jsonBytes);
    if (!doc.isArray() || doc.array().isEmpty())
        return {};
    const QJsonObject item = doc.array().first().toObject();
    const QJsonObject addr = item.value(QStringLiteral("address")).toObject();
    const QString city = firstNonEmpty(addr, {"city", "town", "village", "hamlet", "municipality", "county"});
    const QString region = firstNonEmpty(addr, {"state", "province", "region"});
    const QString country = firstNonEmpty(addr, {"country"});
    const QString postcode = firstNonEmpty(addr, {"postcode"});
    QString name = firstNonEmpty(item, {"name"});
    if (name.isEmpty()) {
        if (!city.isEmpty() && !region.isEmpty())
            name = city + QStringLiteral(", ") + region;
        else if (!city.isEmpty())
            name = city;
        else
            name = query.trimmed();
    }
    bool latOk = false, lonOk = false;
    const double lat = item.value(QStringLiteral("lat")).toString().toDouble(&latOk);
    const double lon = item.value(QStringLiteral("lon")).toString().toDouble(&lonOk);
    if (!latOk || !lonOk)
        return {};
    return {
        {QStringLiteral("name"), name},
        {QStringLiteral("address"), item.value(QStringLiteral("display_name")).toString()},
        {QStringLiteral("query"), query.trimmed()},
        {QStringLiteral("city"), city},
        {QStringLiteral("region"), region},
        {QStringLiteral("country"), country},
        {QStringLiteral("postcode"), postcode},
        {QStringLiteral("latitude"), lat},
        {QStringLiteral("longitude"), lon},
        {QStringLiteral("location_source"), QStringLiteral("named")},
    };
}

QVariantMap JournalService::parseIpLocation(const QByteArray &jsonBytes) {
    const QJsonDocument doc = QJsonDocument::fromJson(jsonBytes);
    if (!doc.isObject())
        return {};
    const QJsonObject obj = doc.object();
    if (!obj.contains(QStringLiteral("latitude")) || !obj.contains(QStringLiteral("longitude")))
        return {};
    const QString city = obj.value(QStringLiteral("city")).toString().trimmed();
    const QString region = obj.value(QStringLiteral("region")).toString().trimmed();
    const QString country = obj.value(QStringLiteral("country_name")).toString().trimmed();
    const QString postcode = obj.value(QStringLiteral("postal")).toString().trimmed();
    QString name;
    if (!city.isEmpty() && !region.isEmpty())
        name = city + QStringLiteral(", ") + region;
    else
        name = !city.isEmpty() ? city : country;
    QStringList addrParts;
    if (!city.isEmpty()) addrParts << city;
    if (!region.isEmpty()) addrParts << region;
    if (!postcode.isEmpty()) addrParts << postcode;
    if (!country.isEmpty()) addrParts << country;
    return {
        {QStringLiteral("name"), name},
        {QStringLiteral("address"), addrParts.join(QStringLiteral(", "))},
        {QStringLiteral("city"), city},
        {QStringLiteral("region"), region},
        {QStringLiteral("country"), country},
        {QStringLiteral("postcode"), postcode},
        {QStringLiteral("latitude"), obj.value(QStringLiteral("latitude")).toDouble()},
        {QStringLiteral("longitude"), obj.value(QStringLiteral("longitude")).toDouble()},
        {QStringLiteral("location_source"), QStringLiteral("device")},
    };
}

void JournalService::loadPlacesForRepo(const QString &repoRoot) {
    QVariantList loaded;
    if (!repoRoot.isEmpty()) {
        QFile file(QDir(repoRoot).filePath(QStringLiteral("places.json")));
        if (file.open(QIODevice::ReadOnly))
            loaded = parsePlacesJson(file.readAll());
    }
    m_savedPlaces = loaded;
    emit placesChanged();
    if (m_currentLocation.isEmpty()) {
        const QVariantMap def = defaultSavedPlace();
        if (!def.isEmpty()) {
            m_currentLocation = def;
            emit resultChanged();
        }
    }
}

QVariantMap JournalService::defaultSavedPlace() const {
    if (m_savedPlaces.isEmpty())
        return {};
    QVariantMap chosen;
    for (const QVariant &v : m_savedPlaces) {
        const QVariantMap m = v.toMap();
        if (m.value(QStringLiteral("key")).toString().compare(QStringLiteral("home"), Qt::CaseInsensitive) == 0) {
            chosen = m;
            break;
        }
    }
    if (chosen.isEmpty())
        chosen = m_savedPlaces.first().toMap();
    chosen.remove(QStringLiteral("key"));
    chosen.remove(QStringLiteral("aliases"));
    chosen.insert(QStringLiteral("location_source"), QStringLiteral("default"));
    return chosen;
}

bool JournalService::selectSavedPlace(const QString &keyOrQuery) {
    const QString needle = normalizePlaceText(keyOrQuery);
    if (needle.isEmpty())
        return false;
    for (const QVariant &v : m_savedPlaces) {
        const QVariantMap m = v.toMap();
        QStringList labels;
        labels << normalizePlaceText(m.value(QStringLiteral("key")).toString());
        labels << normalizePlaceText(m.value(QStringLiteral("name")).toString());
        for (const QString &a : m.value(QStringLiteral("aliases")).toStringList())
            labels << normalizePlaceText(a);
        if (labels.contains(needle)) {
            QVariantMap loc = m;
            loc.remove(QStringLiteral("key"));
            loc.remove(QStringLiteral("aliases"));
            loc.insert(QStringLiteral("query"), keyOrQuery.trimmed());
            loc.insert(QStringLiteral("location_source"), QStringLiteral("saved"));
            m_currentLocation = loc;
            m_lastError.clear();
            emit resultChanged();
            emit locationUpdated(loc);
            return true;
        }
    }
    return false;
}

void JournalService::setManualLocation(const QVariantMap &location) {
    m_currentLocation = location;
    m_lastError.clear();
    emit resultChanged();
    emit locationUpdated(location);
}

void JournalService::setManualWeather(const QVariantMap &weather) {
    m_currentWeather = weather;
    emit resultChanged();
}

void JournalService::setManualMoon(const QVariantMap &moon) {
    m_currentMoon = moon;
    emit resultChanged();
}

void JournalService::refreshMoon(const QDateTime &timestamp) {
    m_currentMoon = moonInfoToMap(calculateMoonPhase(timestamp));
    emit resultChanged();
}

void JournalService::clearError() {
    if (m_lastError.isEmpty())
        return;
    m_lastError.clear();
    emit resultChanged();
}

void JournalService::setBusy(bool busy, const QString &label) {
    m_busy = busy;
    m_busyLabel = label;
    emit busyChanged();
}

void JournalService::setError(const QString &message) {
    m_lastError = message;
    emit resultChanged();
    emit statusNotice(message, true);
}

void JournalService::cancelActiveReply() {
    if (m_activeReply) {
        m_activeReply->disconnect(this);
        m_activeReply->abort();
        m_activeReply->deleteLater();
        m_activeReply = nullptr;
    }
}

void JournalService::lookupPlace(const QString &query) {
    const QString trimmed = query.trimmed();
    if (trimmed.isEmpty()) {
        setError(tr("Enter a place name or address to look up."));
        return;
    }
    // Check saved places first (instant, offline, exact match to SCHEMA.md).
    if (selectSavedPlace(trimmed)) {
        emit statusNotice(tr("Selected saved place: %1").arg(m_currentLocation.value(QStringLiteral("name")).toString()), false);
        return;
    }

    cancelActiveReply();
    m_lastError.clear();
    setBusy(true, tr("LOCATING..."));

    QUrl url(QStringLiteral("https://nominatim.openstreetmap.org/search"));
    QUrlQuery q;
    q.addQueryItem(QStringLiteral("format"), QStringLiteral("jsonv2"));
    q.addQueryItem(QStringLiteral("addressdetails"), QStringLiteral("1"));
    q.addQueryItem(QStringLiteral("limit"), QStringLiteral("1"));
    q.addQueryItem(QStringLiteral("q"), trimmed);
    url.setQuery(q);

    QNetworkRequest req(url);
    req.setRawHeader("User-Agent", kUserAgent);
    req.setTransferTimeout(10000);
    m_lastNominatimMs = QDateTime::currentMSecsSinceEpoch();

    QNetworkReply *reply = m_nam.get(req);
    m_activeReply = reply;
    connect(reply, &QNetworkReply::finished, this, [this, reply, trimmed] {
        const QByteArray body = reply->readAll();
        const bool ok = (reply->error() == QNetworkReply::NoError);
        const QString errStr = reply->errorString();
        reply->deleteLater();
        if (m_activeReply == reply)
            m_activeReply = nullptr;
        setBusy(false);

        if (!ok) {
            setError(tr("Location lookup failed: %1").arg(errStr));
            return;
        }
        const QVariantMap parsed = parseNominatimSearch(body, trimmed);
        if (parsed.isEmpty()) {
            setError(tr("No location found for \"%1\".").arg(trimmed));
            return;
        }
        m_currentLocation = parsed;
        emit resultChanged();
        emit locationUpdated(parsed);
        emit statusNotice(tr("Location set: %1").arg(parsed.value(QStringLiteral("name")).toString()), false);
    });
}

void JournalService::detectLocationByIp() {
    cancelActiveReply();
    m_lastError.clear();
    setBusy(true, tr("DETECTING..."));

    QNetworkRequest req(QUrl(QStringLiteral("https://ipapi.co/json/")));
    req.setRawHeader("User-Agent", kUserAgent);
    req.setTransferTimeout(10000);

    QNetworkReply *reply = m_nam.get(req);
    m_activeReply = reply;
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        const QByteArray body = reply->readAll();
        const bool ok = (reply->error() == QNetworkReply::NoError);
        const QString errStr = reply->errorString();
        reply->deleteLater();
        if (m_activeReply == reply)
            m_activeReply = nullptr;
        setBusy(false);

        if (!ok) {
            setError(tr("Auto location failed: %1").arg(errStr));
            return;
        }
        const QVariantMap parsed = parseIpLocation(body);
        if (parsed.isEmpty()) {
            setError(tr("Could not determine location from IP."));
            return;
        }
        m_currentLocation = parsed;
        emit resultChanged();
        emit locationUpdated(parsed);
        emit statusNotice(tr("Detected location: %1").arg(parsed.value(QStringLiteral("name")).toString()), false);
    });
}

void JournalService::fetchWeatherForCurrentLocation() {
    if (!m_currentLocation.contains(QStringLiteral("latitude"))
        || !m_currentLocation.contains(QStringLiteral("longitude"))) {
        setError(tr("Set a location before fetching weather."));
        return;
    }
    fetchWeather(m_currentLocation.value(QStringLiteral("latitude")).toDouble(),
                 m_currentLocation.value(QStringLiteral("longitude")).toDouble());
}

void JournalService::fetchWeather(double latitude, double longitude) {
    cancelActiveReply();
    m_lastError.clear();
    setBusy(true, tr("FETCHING WX..."));
    refreshMoon();

    QUrl url(QStringLiteral("https://api.open-meteo.com/v1/forecast"));
    QUrlQuery q;
    q.addQueryItem(QStringLiteral("latitude"), QString::number(latitude, 'f', 6));
    q.addQueryItem(QStringLiteral("longitude"), QString::number(longitude, 'f', 6));
    q.addQueryItem(QStringLiteral("current"), QStringLiteral("temperature_2m,apparent_temperature,relative_humidity_2m,weather_code,wind_speed_10m,wind_direction_10m"));
    q.addQueryItem(QStringLiteral("temperature_unit"), QStringLiteral("fahrenheit"));
    q.addQueryItem(QStringLiteral("wind_speed_unit"), QStringLiteral("mph"));
    q.addQueryItem(QStringLiteral("timezone"), QStringLiteral("auto"));
    url.setQuery(q);

    QNetworkRequest req(url);
    req.setRawHeader("User-Agent", kUserAgent);
    req.setTransferTimeout(10000);

    QNetworkReply *reply = m_nam.get(req);
    m_activeReply = reply;
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        const QByteArray body = reply->readAll();
        const bool ok = (reply->error() == QNetworkReply::NoError);
        const QString errStr = reply->errorString();
        reply->deleteLater();
        if (m_activeReply == reply)
            m_activeReply = nullptr;
        setBusy(false);

        if (!ok) {
            setError(tr("Weather fetch failed: %1").arg(errStr));
            return;
        }
        const QVariantMap wx = parseOpenMeteoCurrent(body);
        if (wx.isEmpty()) {
            setError(tr("Weather response was incomplete."));
            return;
        }
        m_currentWeather = wx;
        emit resultChanged();
        emit weatherUpdated(wx);
        emit statusNotice(tr("Weather: %1°F, %2")
                              .arg(QString::number(wx.value(QStringLiteral("temperature_f")).toDouble(), 'f', 1),
                                   wx.value(QStringLiteral("conditions")).toString()),
                          false);
    });
}

bool JournalService::splitFrontMatter(const QString &markdown, QString *outFrontMatter, QString *outBody) {
    if (!markdown.startsWith(QStringLiteral("---\n"))) {
        if (outFrontMatter) outFrontMatter->clear();
        if (outBody) *outBody = markdown;
        return false;
    }
    const qsizetype endIdx = markdown.indexOf(QStringLiteral("\n---"), 3);
    if (endIdx < 0) {
        if (outFrontMatter) outFrontMatter->clear();
        if (outBody) *outBody = markdown;
        return false;
    }
    qsizetype bodyStart = endIdx + 4;
    if (bodyStart < markdown.size() && markdown.at(bodyStart) == QChar('\n'))
        ++bodyStart;
    if (bodyStart < markdown.size() && markdown.at(bodyStart) == QChar('\n'))
        ++bodyStart;
    if (outFrontMatter)
        *outFrontMatter = markdown.mid(4, endIdx - 4);
    if (outBody)
        *outBody = markdown.mid(bodyStart);
    return true;
}

QVariantMap JournalService::parseFrontMatterSummary(const QString &markdown) {
    QString fm;
    if (!splitFrontMatter(markdown, &fm, nullptr))
        return {};

    QVariantMap out;
    QVariantMap location;
    QVariantMap weather;
    QVariantMap moon;
    QStringList tags;
    QString mediaBlock;
    QStringList lines = fm.split(QChar('\n'));
    QString section;
    bool inConflict = false;

    for (const QString &rawLine : lines) {
        if (rawLine.startsWith(QStringLiteral("<<<<<<<"))) {
            inConflict = true;
            continue;
        }
        if (rawLine.startsWith(QStringLiteral("=======")))
            continue;
        if (rawLine.startsWith(QStringLiteral(">>>>>>>"))) {
            inConflict = false;
            continue;
        }
        if (inConflict)
            continue;

        const QString trimmed = rawLine.trimmed();
        if (trimmed.isEmpty() || trimmed.startsWith('#'))
            continue;

        const bool indented = rawLine.startsWith(' ') || rawLine.startsWith('\t');
        if (indented && section == QStringLiteral("media")) {
            mediaBlock += rawLine + QChar('\n');
            continue;
        }
        if (indented && trimmed.startsWith(QStringLiteral("- ")) && section == QStringLiteral("tags")) {
            const QString tag = unquoteYamlScalar(trimmed.mid(2));
            if (!tag.isEmpty())
                tags.append(tag);
            continue;
        }

        const qsizetype colon = trimmed.indexOf(':');
        if (colon <= 0)
            continue;
        const QString key = trimmed.left(colon).trimmed();
        const QString val = trimmed.mid(colon + 1).trimmed();

        if (!indented) {
            if (val.isEmpty()) {
                section = key;
                continue;
            }
            section.clear();
            if (key == QStringLiteral("tags") && val == QStringLiteral("[]")) {
                tags.clear();
            } else if (key == QStringLiteral("media")) {
                mediaBlock.clear();
            } else {
                out.insert(key, unquoteYamlScalar(val));
            }
        } else if (section == QStringLiteral("location")) {
            if (key == QStringLiteral("latitude") || key == QStringLiteral("longitude"))
                location.insert(key, val.toDouble());
            else
                location.insert(key, unquoteYamlScalar(val));
        } else if (section == QStringLiteral("weather")) {
            if (key == QStringLiteral("temperature_f") || key == QStringLiteral("feels_like_f")
                || key == QStringLiteral("wind_mph"))
                weather.insert(key, val.toDouble());
            else if (key == QStringLiteral("wmo_code") || key == QStringLiteral("humidity_pct")
                     || key == QStringLiteral("wind_direction_deg"))
                weather.insert(key, val.toInt());
            else
                weather.insert(key, unquoteYamlScalar(val));
        } else if (section == QStringLiteral("moon")) {
            if (key == QStringLiteral("illumination_pct"))
                moon.insert(key, val.toInt());
            else if (key == QStringLiteral("age_days"))
                moon.insert(key, val.toDouble());
            else
                moon.insert(key, unquoteYamlScalar(val));
        }
    }

    if (!mediaBlock.isEmpty())
        out.insert(QStringLiteral("_raw_media_block"), mediaBlock);

    out.insert(QStringLiteral("tags"), tags);
    if (!location.isEmpty())
        out.insert(QStringLiteral("location"), location);
    if (!weather.isEmpty())
        out.insert(QStringLiteral("weather"), weather);
    if (!moon.isEmpty())
        out.insert(QStringLiteral("moon"), moon);
    return out;
}

QString JournalService::yamlQuoteIfNeeded(const QString &value) {
    if (value.isEmpty())
        return QStringLiteral("\"\"");
    if (looksNumericOrBool(value) || value.contains(':') || value.contains('#')
        || value.contains('"') || value.contains('\'') || value.contains('\n')
        || value.startsWith(' ') || value.endsWith(' ')
        || value.startsWith('[') || value.startsWith('{') || value.startsWith('*')) {
        QString escaped = value;
        escaped.replace(QStringLiteral("\\"), QStringLiteral("\\\\"));
        escaped.replace(QStringLiteral("\""), QStringLiteral("\\\""));
        escaped.replace(QChar('\n'), QStringLiteral(" "));
        return QChar('"') + escaped + QChar('"');
    }
    return value;
}

QString JournalService::buildFrontMatter(const QVariantMap &meta) {
    QStringList lines;
    lines << QStringLiteral("---");
    auto addScalar = [&](const QString &key, const QString &val) {
        if (!val.isEmpty())
            lines << QStringLiteral("%1: %2").arg(key, yamlQuoteIfNeeded(val));
    };

    addScalar(QStringLiteral("id"), meta.value(QStringLiteral("id")).toString());
    addScalar(QStringLiteral("created"), meta.value(QStringLiteral("created")).toString());
    addScalar(QStringLiteral("timezone"), meta.value(QStringLiteral("timezone")).toString());
    if (const QString title = meta.value(QStringLiteral("title")).toString().trimmed(); !title.isEmpty())
        lines << QStringLiteral("title: %1").arg(yamlQuoteIfNeeded(title));

    const QStringList tags = meta.value(QStringLiteral("tags")).toStringList();
    if (tags.isEmpty()) {
        lines << QStringLiteral("tags: []");
    } else {
        lines << QStringLiteral("tags:");
        for (const QString &t : tags) {
            const QString clean = t.trimmed();
            if (!clean.isEmpty())
                lines << QStringLiteral("  - %1").arg(yamlQuoteIfNeeded(clean));
        }
    }

    const QVariantMap loc = meta.value(QStringLiteral("location")).toMap();
    if (!loc.isEmpty() && loc.contains(QStringLiteral("latitude")) && loc.contains(QStringLiteral("longitude"))) {
        lines << QStringLiteral("location:");
        const QStringList strKeys{QStringLiteral("name"), QStringLiteral("address"), QStringLiteral("query"),
                                  QStringLiteral("city"), QStringLiteral("region"), QStringLiteral("country"),
                                  QStringLiteral("postcode")};
        for (const QString &k : strKeys) {
            const QString v = loc.value(k).toString().trimmed();
            if (!v.isEmpty()) {
                if (k == QStringLiteral("postcode"))
                    lines << QStringLiteral("  postcode: \"%1\"").arg(v);
                else
                    lines << QStringLiteral("  %1: %2").arg(k, yamlQuoteIfNeeded(v));
            }
        }
        lines << QStringLiteral("  latitude: %1").arg(QString::number(loc.value(QStringLiteral("latitude")).toDouble(), 'f', 7));
        lines << QStringLiteral("  longitude: %1").arg(QString::number(loc.value(QStringLiteral("longitude")).toDouble(), 'f', 7));
        const QString src = loc.value(QStringLiteral("location_source")).toString().trimmed();
        lines << QStringLiteral("  location_source: %1").arg(src.isEmpty() ? QStringLiteral("default") : src);
    }

    const QVariantMap wx = meta.value(QStringLiteral("weather")).toMap();
    if (!wx.isEmpty() && wx.contains(QStringLiteral("temperature_f"))) {
        lines << QStringLiteral("weather:");
        lines << QStringLiteral("  temperature_f: %1").arg(QString::number(wx.value(QStringLiteral("temperature_f")).toDouble(), 'f', 1));
        lines << QStringLiteral("  feels_like_f: %1").arg(QString::number(wx.value(QStringLiteral("feels_like_f")).toDouble(), 'f', 1));
        lines << QStringLiteral("  conditions: %1").arg(yamlQuoteIfNeeded(wx.value(QStringLiteral("conditions")).toString()));
        lines << QStringLiteral("  wmo_code: %1").arg(wx.value(QStringLiteral("wmo_code")).toInt());
        lines << QStringLiteral("  humidity_pct: %1").arg(wx.value(QStringLiteral("humidity_pct")).toInt());
        lines << QStringLiteral("  wind_mph: %1").arg(QString::number(wx.value(QStringLiteral("wind_mph")).toDouble(), 'f', 1));
        lines << QStringLiteral("  wind_direction_deg: %1").arg(wx.value(QStringLiteral("wind_direction_deg")).toInt());
        lines << QStringLiteral("  weather_provider: open-meteo");
    }

    const QVariantMap moon = meta.value(QStringLiteral("moon")).toMap();
    if (!moon.isEmpty() && !moon.value(QStringLiteral("phase")).toString().isEmpty()) {
        lines << QStringLiteral("moon:");
        lines << QStringLiteral("  phase: %1").arg(yamlQuoteIfNeeded(moon.value(QStringLiteral("phase")).toString()));
        lines << QStringLiteral("  illumination_pct: %1").arg(moon.value(QStringLiteral("illumination_pct")).toInt());
    }

    const QString rawMedia = meta.value(QStringLiteral("_raw_media_block")).toString();
    if (!rawMedia.isEmpty()) {
        lines << QStringLiteral("media:");
        for (const QString &ml : rawMedia.split(QChar('\n'), Qt::SkipEmptyParts))
            lines << ml;
    } else {
        lines << QStringLiteral("media: []");
    }
    const QString entrySource = meta.value(QStringLiteral("entry_source")).toString().trimmed();
    lines << QStringLiteral("entry_source: %1").arg(entrySource.isEmpty() ? QStringLiteral("app") : entrySource);
    lines << QStringLiteral("---");
    return lines.join(QChar('\n'));
}

QString JournalService::upsertFrontMatter(const QString &markdown, const QVariantMap &meta) {
    QString oldFm, body;
    const bool hadFm = splitFrontMatter(markdown, &oldFm, &body);
    QVariantMap merged = hadFm ? parseFrontMatterSummary(markdown) : QVariantMap();
    for (auto it = meta.begin(); it != meta.end(); ++it) {
        if (it.value().isValid())
            merged.insert(it.key(), it.value());
    }
    const QString fm = buildFrontMatter(merged);
    return fm + QStringLiteral("\n\n") + (hadFm ? body : markdown);
}
