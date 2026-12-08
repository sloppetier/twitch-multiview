#include "InstallDialog.h"
#include "StreamlinkInstaller.h"

#include <QLabel>
#include <QProgressBar>
#include <QPushButton>
#include <QVBoxLayout>

InstallDialog::InstallDialog(const ProxyConfig &proxy, QWidget *parent)
    : QDialog(parent), m_installer(new StreamlinkInstaller(proxy, this))
{
    setWindowTitle(QStringLiteral("Установка Streamlink"));
    setMinimumWidth(480);
    auto *lay = new QVBoxLayout(this);
    m_status = new QLabel(QStringLiteral("Подготовка…"), this);
    m_status->setWordWrap(true);
    m_status->setTextInteractionFlags(Qt::TextSelectableByMouse);
    m_bar = new QProgressBar(this);
    m_bar->setRange(0, 0);
    m_button = new QPushButton(QStringLiteral("Отмена"), this);
    auto *note = new QLabel(proxy.isEnabled()
                                ? QStringLiteral("Загрузка идёт через прокси %1").arg(proxy.toUrl(true))
                                : QStringLiteral("Источник: официальные сборки Streamlink на GitHub"),
                            this);
    note->setStyleSheet(QStringLiteral("color: gray;"));
    lay->addWidget(m_status);
    lay->addWidget(m_bar);
    lay->addWidget(note);
    lay->addWidget(m_button, 0, Qt::AlignRight);

    connect(m_button, &QPushButton::clicked, this, [this] {
        if (m_finished)
            accept();
        else
            m_installer->cancel();
    });
    connect(m_installer, &StreamlinkInstaller::status, m_status, &QLabel::setText);
    connect(m_installer, &StreamlinkInstaller::progress, this, [this](qint64 rec, qint64 total) {
        if (total <= 0) {
            m_bar->setRange(0, 0);
            return;
        }
        m_bar->setRange(0, 1000);
        m_bar->setValue(static_cast<int>(rec * 1000 / total));
        m_bar->setFormat(QStringLiteral("%1 / %2 МБ").arg(rec / 1048576.0, 0, 'f', 1).arg(total / 1048576.0, 0, 'f', 1));
    });
    connect(m_installer, &StreamlinkInstaller::finished, this, [this](bool ok, const QString &msg) {
        m_finished = true;
        m_ok = ok;
        m_message = msg;
        m_status->setText(ok ? msg : QStringLiteral("Ошибка: %1").arg(msg));
        m_bar->setRange(0, 1);
        m_bar->setValue(ok ? 1 : 0);
        m_bar->setFormat(ok ? QStringLiteral("Готово") : QStringLiteral("Не удалось"));
        m_button->setText(QStringLiteral("Закрыть"));
    });
}

void InstallDialog::showEvent(QShowEvent *e)
{
    QDialog::showEvent(e);
    if (!m_started) {
        m_started = true;
        m_installer->start();
    }
}

void InstallDialog::reject()
{
    if (!m_finished) {
        m_installer->cancel();
        return; // finished() will switch the button to "Закрыть"
    }
    QDialog::reject();
}
