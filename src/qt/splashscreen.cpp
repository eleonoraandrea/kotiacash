// Copyright (c) 2011-2015 The Bitcoin Core developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#if defined(HAVE_CONFIG_H)
#include "config/bitcoin-config.h"
#endif

#include "splashscreen.h"

#include "networkstyle.h"

#include <boost/bind.hpp>
using namespace boost::placeholders;

#include "clientversion.h"
#include "init.h"
#include "util.h"
#include "ui_interface.h"
#include "version.h"

#ifdef ENABLE_WALLET
#include "wallet/wallet.h"
#endif

#include <QApplication>
#include <QCloseEvent>
#include <QDesktopWidget>
#include <QPainter>
#include <QRadialGradient>

SplashScreen::SplashScreen(Qt::WindowFlags f, const NetworkStyle *networkStyle) :
    QWidget(0, f), curAlignment(0)
{
    float devicePixelRatio = 1.0;
#if QT_VERSION > 0x050100
    devicePixelRatio = ((QGuiApplication*)QCoreApplication::instance())->devicePixelRatio();
#endif

    const QString titleText    = tr(PACKAGE_NAME);
    const QString versionText  = QString("Version %1").arg(QString::fromStdString(FormatFullVersion()));
    const QString taglineText  = tr("Secure. Private. Proof-of-Stake.");
    const QString copyrightText = QString("%1 2009-%2 The Bitcoin Core developers  |  %1 2014-2018 The Blackcoin developers  |  %1 2026 Kotia developers")
                                      .arg(QChar(0xA9)).arg(COPYRIGHT_YEAR);
    const QString titleAddText = networkStyle->getTitleAddText();
    const QString font         = QApplication::font().toString();

    const int splashW = 640;
    const int splashH = 360;
    QSize splashSize(splashW * devicePixelRatio, splashH * devicePixelRatio);
    pixmap = QPixmap(splashSize);
    pixmap.fill(Qt::transparent);

#if QT_VERSION > 0x050100
    pixmap.setDevicePixelRatio(devicePixelRatio);
#endif

    QPainter pixPaint(&pixmap);
    pixPaint.setRenderHint(QPainter::Antialiasing, true);
    pixPaint.setRenderHint(QPainter::SmoothPixmapTransform, true);

    // Background
    QLinearGradient gradient(0, 0, splashW, splashH);
    gradient.setColorAt(0.0, QColor(14, 24, 44));
    gradient.setColorAt(0.55, QColor(18, 32, 58));
    gradient.setColorAt(1.0, QColor(8, 14, 28));
    pixPaint.fillRect(0, 0, splashW, splashH, gradient);

    // Subtle accent glow behind logo area
    QRadialGradient glow(170, 170, 170);
    glow.setColorAt(0.0, QColor(0, 180, 220, 55));
    glow.setColorAt(1.0, QColor(0, 180, 220, 0));
    pixPaint.fillRect(0, 0, splashW, splashH, glow);

    // Accent line at bottom
    QLinearGradient lineGrad(0, 0, splashW, 0);
    lineGrad.setColorAt(0.0, QColor(0, 212, 255, 0));
    lineGrad.setColorAt(0.2, QColor(0, 212, 255, 180));
    lineGrad.setColorAt(0.8, QColor(0, 212, 255, 180));
    lineGrad.setColorAt(1.0, QColor(0, 212, 255, 0));
    pixPaint.fillRect(0, splashH - 3, splashW, 3, lineGrad);

    // Logo
    const QSize requiredSize(1024, 1024);
    QPixmap icon(networkStyle->getAppIcon().pixmap(requiredSize));
    const int logoSize = 210;
    const int logoX = 40;
    const int logoY = (splashH - logoSize) / 2 - 10;
    QRect rectIcon(logoX, logoY, logoSize, logoSize);
    pixPaint.drawPixmap(rectIcon, icon);

    // Text column
    const int textX = logoX + logoSize + 36;
    const int textRight = splashW - 32;
    const int textW = textRight - textX;

    QFont titleFont(font, 34);
    titleFont.setWeight(QFont::Bold);
    pixPaint.setFont(titleFont);
    pixPaint.setPen(QColor(236, 244, 255));
    pixPaint.drawText(QRect(textX, 88, textW, 48), Qt::AlignLeft | Qt::AlignVCenter, titleText);

    QFont versionFont(font, 13);
    pixPaint.setFont(versionFont);
    pixPaint.setPen(QColor(0, 212, 255));
    pixPaint.drawText(QRect(textX, 136, textW, 24), Qt::AlignLeft | Qt::AlignVCenter, versionText);

    QFont taglineFont(font, 11);
    pixPaint.setFont(taglineFont);
    pixPaint.setPen(QColor(170, 190, 210));
    pixPaint.drawText(QRect(textX, 168, textW, 22), Qt::AlignLeft | Qt::AlignVCenter, taglineText);

    if (!titleAddText.isEmpty()) {
        QFont badgeFont(font, 10);
        badgeFont.setWeight(QFont::Bold);
        pixPaint.setFont(badgeFont);
        QFontMetrics bfm(badgeFont);
        int bw = bfm.horizontalAdvance(titleAddText) + 18;
        QRect badge(textRight - bw, 24, bw, 24);
        pixPaint.setPen(Qt::NoPen);
        pixPaint.setBrush(QColor(0, 212, 255, 35));
        pixPaint.drawRoundedRect(badge, 12, 12);
        pixPaint.setPen(QColor(0, 212, 255));
        pixPaint.drawText(badge, Qt::AlignCenter, titleAddText);
    }

    // Copyright - small, bottom area above status
    QFont copyrightFont(font, 7);
    pixPaint.setFont(copyrightFont);
    pixPaint.setPen(QColor(120, 140, 160));
    QRect copyrightRect(20, splashH - 34, splashW - 40, 14);
    QString elidedCopyright = QFontMetrics(copyrightFont).elidedText(copyrightText, Qt::ElideRight, copyrightRect.width());
    pixPaint.drawText(copyrightRect, Qt::AlignLeft | Qt::AlignVCenter, elidedCopyright);

    pixPaint.end();

    setWindowTitle(titleText + " " + titleAddText);

    QRect r(QPoint(), QSize(pixmap.size().width() / devicePixelRatio, pixmap.size().height() / devicePixelRatio));
    resize(r.size());
    setFixedSize(r.size());
    move(QApplication::desktop()->screenGeometry().center() - r.center());

    subscribeToCoreSignals();
}

SplashScreen::~SplashScreen()
{
    unsubscribeFromCoreSignals();
}

void SplashScreen::slotFinish(QWidget *mainWin)
{
    Q_UNUSED(mainWin);

    /* If the window is minimized, hide() will be ignored. */
    /* Make sure we de-minimize the splashscreen window before hiding */
    if (isMinimized())
        showNormal();
    hide();
    deleteLater(); // No more need for this
}

static void InitMessage(SplashScreen *splash, const std::string &message)
{
    QMetaObject::invokeMethod(splash, "showMessage",
        Qt::QueuedConnection,
        Q_ARG(QString, QString::fromStdString(message)),
        Q_ARG(int, Qt::AlignBottom|Qt::AlignHCenter),
        Q_ARG(QColor, QColor(0,212,255)));
}

static void ShowProgress(SplashScreen *splash, const std::string &title, int nProgress)
{
    InitMessage(splash, title + strprintf("%d", nProgress) + "%");
}

#ifdef ENABLE_WALLET
static void ConnectWallet(SplashScreen *splash, CWallet* wallet)
{
    wallet->ShowProgress.connect(boost::bind(ShowProgress, splash, _1, _2));
}
#endif

void SplashScreen::subscribeToCoreSignals()
{
    // Connect signals to client
    uiInterface.InitMessage.connect(boost::bind(InitMessage, this, _1));
    uiInterface.ShowProgress.connect(boost::bind(ShowProgress, this, _1, _2));
#ifdef ENABLE_WALLET
    uiInterface.LoadWallet.connect(boost::bind(ConnectWallet, this, _1));
#endif
}

void SplashScreen::unsubscribeFromCoreSignals()
{
    // Disconnect signals from client
    uiInterface.InitMessage.disconnect(boost::bind(InitMessage, this, _1));
    uiInterface.ShowProgress.disconnect(boost::bind(ShowProgress, this, _1, _2));
#ifdef ENABLE_WALLET
    if(pwalletMain)
        pwalletMain->ShowProgress.disconnect(boost::bind(ShowProgress, this, _1, _2));
#endif
}

void SplashScreen::showMessage(const QString &message, int alignment, const QColor &color)
{
    curMessage = message;
    curAlignment = alignment;
    curColor = color;
    update();
}

void SplashScreen::paintEvent(QPaintEvent *event)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.drawPixmap(0, 0, pixmap);

    if (!curMessage.isEmpty()) {
        QRect statusRect(0, height() - 58, width(), 22);
        painter.fillRect(statusRect, QColor(8, 14, 28, 120));
        painter.setPen(curColor.isValid() ? curColor : QColor(0, 212, 255));
        QFont statusFont = QApplication::font();
        statusFont.setPointSize(9);
        painter.setFont(statusFont);
        painter.drawText(statusRect.adjusted(20, 0, -20, 0), Qt::AlignLeft | Qt::AlignVCenter, curMessage);
    }
}

void SplashScreen::closeEvent(QCloseEvent *event)
{
    StartShutdown(); // allows an "emergency" shutdown during startup
    event->ignore();
}
