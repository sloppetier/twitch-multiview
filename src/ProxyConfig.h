#pragma once
#include <QNetworkProxy>
#include <QString>

class QSettings;

struct ProxyConfig {
    enum class Type { None = 0, Http = 1, Socks5 = 2 };

    Type type = Type::None;
    QString host;
    quint16 port = 0;
    QString user;
    QString password;
    bool remoteDns = true; // SOCKS5: resolve hostnames on the proxy (socks5h://)

    bool isEnabled() const { return type != Type::None && !host.trimmed().isEmpty() && port != 0; }

    // URL for streamlink --http-proxy, e.g. "socks5h://user:pass@host:1080".
    // maskPassword=true replaces the password with "***" (for logs).
    QString toUrl(bool maskPassword = false) const;

    // Same proxy for the app's own network requests (Streamlink download).
    QNetworkProxy toNetworkProxy() const;

    void load(const QSettings &s);
    void save(QSettings &s) const;

    bool operator==(const ProxyConfig &o) const;
    bool operator!=(const ProxyConfig &o) const { return !(*this == o); }
};
