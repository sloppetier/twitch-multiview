#include "ProxyConfig.h"

#include <QSettings>
#include <QUrl>

QString ProxyConfig::toUrl(bool maskPassword) const
{
    if (!isEnabled())
        return {};

    QString scheme;
    switch (type) {
    case Type::Http:   scheme = QStringLiteral("http"); break;
    case Type::Socks5: scheme = remoteDns ? QStringLiteral("socks5h") : QStringLiteral("socks5"); break;
    case Type::None:   return {};
    }

    QString auth;
    if (!user.isEmpty()) {
        auth = QString::fromLatin1(QUrl::toPercentEncoding(user));
        if (!password.isEmpty()) {
            auth += QLatin1Char(':');
            auth += maskPassword ? QStringLiteral("***")
                                 : QString::fromLatin1(QUrl::toPercentEncoding(password));
        }
        auth += QLatin1Char('@');
    }

    QString h = host.trimmed();
    if (h.contains(QLatin1Char(':')) && !h.startsWith(QLatin1Char('[')))
        h = QLatin1Char('[') + h + QLatin1Char(']'); // IPv6 literal

    // Plain concatenation: percent-encoded credentials contain "%3A" etc., which
    // QString::arg() would treat as placeholders.
    return scheme + QStringLiteral("://") + auth + h + QLatin1Char(':') + QString::number(port);
}

QNetworkProxy ProxyConfig::toNetworkProxy() const
{
    if (!isEnabled())
        return QNetworkProxy(QNetworkProxy::NoProxy);
    QNetworkProxy p(type == Type::Http ? QNetworkProxy::HttpProxy : QNetworkProxy::Socks5Proxy,
                    host.trimmed(), port, user, password);
    if (type == Type::Socks5 && remoteDns)
        p.setCapabilities(p.capabilities() | QNetworkProxy::HostNameLookupCapability);
    return p;
}

void ProxyConfig::load(const QSettings &s)
{
    const int t = s.value(QStringLiteral("proxy/type"), 0).toInt();
    type = (t == 1) ? Type::Http : (t == 2) ? Type::Socks5 : Type::None;
    host = s.value(QStringLiteral("proxy/host")).toString();
    port = static_cast<quint16>(s.value(QStringLiteral("proxy/port"), 0).toUInt());
    user = s.value(QStringLiteral("proxy/user")).toString();
    password = s.value(QStringLiteral("proxy/password")).toString();
    remoteDns = s.value(QStringLiteral("proxy/remoteDns"), true).toBool();
}

void ProxyConfig::save(QSettings &s) const
{
    s.setValue(QStringLiteral("proxy/type"), static_cast<int>(type));
    s.setValue(QStringLiteral("proxy/host"), host);
    s.setValue(QStringLiteral("proxy/port"), port);
    s.setValue(QStringLiteral("proxy/user"), user);
    s.setValue(QStringLiteral("proxy/password"), password);
    s.setValue(QStringLiteral("proxy/remoteDns"), remoteDns);
}

bool ProxyConfig::operator==(const ProxyConfig &o) const
{
    return type == o.type && host == o.host && port == o.port && user == o.user
        && password == o.password && remoteDns == o.remoteDns;
}
