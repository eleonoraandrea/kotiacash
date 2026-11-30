// Copyright (c) 2011-2015 The Bitcoin Core developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include "overviewpage.h"
#include "ui_overviewpage.h"

#include "askpassphrasedialog.h"
#include "bitcoinunits.h"
#include "chainparams.h"
#include "clientmodel.h"
#include "guiconstants.h"
#include "guiutil.h"
#include "optionsmodel.h"
#include "platformstyle.h"
#include "transactionfilterproxy.h"
#include "transactiontablemodel.h"
#include "walletmodel.h"

#include <QAbstractItemDelegate>
#include <QPainter>
#include <QSettings>
#include <QTimer>

#define DECORATION_SIZE 54
#define NUM_ITEMS 5
#define STAKING_REFRESH_MS 5000

class TxViewDelegate : public QAbstractItemDelegate
{
    Q_OBJECT
public:
    TxViewDelegate(const PlatformStyle *_platformStyle, QObject *parent=nullptr):
        QAbstractItemDelegate(parent), unit(BitcoinUnits::BTC),
        platformStyle(_platformStyle)
    {

    }

    inline void paint(QPainter *painter, const QStyleOptionViewItem &option,
                      const QModelIndex &index ) const
    {
        painter->save();

        QIcon icon = qvariant_cast<QIcon>(index.data(TransactionTableModel::RawDecorationRole));
        QRect mainRect = option.rect;
        QRect decorationRect(mainRect.topLeft(), QSize(DECORATION_SIZE, DECORATION_SIZE));
        int xspace = DECORATION_SIZE + 8;
        int ypad = 6;
        int halfheight = (mainRect.height() - 2*ypad)/2;
        QRect amountRect(mainRect.left() + xspace, mainRect.top()+ypad, mainRect.width() - xspace, halfheight);
        QRect addressRect(mainRect.left() + xspace, mainRect.top()+ypad+halfheight, mainRect.width() - xspace, halfheight);
        icon = platformStyle->SingleColorIcon(icon);
        icon.paint(painter, decorationRect);

        QDateTime date = index.data(TransactionTableModel::DateRole).toDateTime();
        QString address = index.data(Qt::DisplayRole).toString();
        qint64 amount = index.data(TransactionTableModel::AmountRole).toLongLong();
        bool confirmed = index.data(TransactionTableModel::ConfirmedRole).toBool();
        QVariant value = index.data(Qt::ForegroundRole);
        QColor foreground = option.palette.color(QPalette::Text);
        if(value.canConvert<QBrush>())
        {
            QBrush brush = qvariant_cast<QBrush>(value);
            foreground = brush.color();
        }

        painter->setPen(foreground);
        QRect boundingRect;
        painter->drawText(addressRect, Qt::AlignLeft|Qt::AlignVCenter, address, &boundingRect);

        if (index.data(TransactionTableModel::WatchonlyRole).toBool())
        {
            QIcon iconWatchonly = qvariant_cast<QIcon>(index.data(TransactionTableModel::WatchonlyDecorationRole));
            QRect watchonlyRect(boundingRect.right() + 5, mainRect.top()+ypad+halfheight, 16, halfheight);
            iconWatchonly.paint(painter, watchonlyRect);
        }

        if(amount < 0)
        {
            foreground = COLOR_NEGATIVE;
        }
        else if(!confirmed)
        {
            foreground = COLOR_UNCONFIRMED;
        }
        else
        {
            foreground = option.palette.color(QPalette::Text);
        }
        painter->setPen(foreground);
        QString amountText = BitcoinUnits::formatWithUnit(unit, amount, true, BitcoinUnits::separatorAlways);
        if(!confirmed)
        {
            amountText = QString("[") + amountText + QString("]");
        }
        painter->drawText(amountRect, Qt::AlignRight|Qt::AlignVCenter, amountText);

        painter->setPen(option.palette.color(QPalette::Text));
        painter->drawText(amountRect, Qt::AlignLeft|Qt::AlignVCenter, GUIUtil::dateTimeStr(date));

        painter->restore();
    }

    inline QSize sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const
    {
        return QSize(DECORATION_SIZE, DECORATION_SIZE);
    }

    int unit;
    const PlatformStyle *platformStyle;

};
#include "overviewpage.moc"

OverviewPage::OverviewPage(const PlatformStyle *platformStyle, QWidget *parent) :
    QWidget(parent),
    ui(new Ui::OverviewPage),
    clientModel(0),
    walletModel(0),
    currentBalance(-1),
    currentUnconfirmedBalance(-1),
    currentImmatureBalance(-1),
    currentStake(-1),
    currentWatchOnlyBalance(-1),
    currentWatchUnconfBalance(-1),
    currentWatchImmatureBalance(-1),
    currentWatchOnlyStake(-1),
    txdelegate(new TxViewDelegate(platformStyle, this)),
    stakingTimer(0),
    updatingStakingButton(false)
{
    ui->setupUi(this);

    // The visual styling lives in overviewpage.ui so that the designer preview
    // matches what users actually see.
    ui->topLayout->setContentsMargins(12, 12, 12, 12);
    ui->topLayout->setSpacing(12);
    ui->balanceLayout->setContentsMargins(18, 16, 18, 16);
    ui->activityLayout->setContentsMargins(18, 16, 18, 16);

    // use a SingleColorIcon for the "out of sync warning" icon
    QIcon icon = platformStyle->SingleColorIcon(":/icons/warning");
    icon.addPixmap(icon.pixmap(QSize(64,64), QIcon::Normal), QIcon::Disabled); // also set the disabled icon because we are using a disabled QPushButton to work around missing HiDPI support of QLabel (https://bugreports.qt.io/browse/QTBUG-42503)
    ui->syncWarning->setIcon(icon);

    // Recent transactions
    ui->listTransactions->setItemDelegate(txdelegate);
    ui->listTransactions->setIconSize(QSize(DECORATION_SIZE, DECORATION_SIZE));
    ui->listTransactions->setMinimumHeight(NUM_ITEMS * (DECORATION_SIZE + 2));
    ui->listTransactions->setAttribute(Qt::WA_MacShowFocusRect, false);
    ui->emptyActivity->setVisible(true);

    connect(ui->listTransactions, SIGNAL(clicked(QModelIndex)), this, SLOT(handleTransactionClicked(QModelIndex)));
    connect(ui->syncWarning, SIGNAL(clicked()), this, SLOT(handleOutOfSyncWarningClicks()));
    connect(ui->sendButton, SIGNAL(clicked()), this, SIGNAL(sendCoinsClicked()));
    connect(ui->receiveButton, SIGNAL(clicked()), this, SIGNAL(receiveCoinsClicked()));
    connect(ui->historyButton, SIGNAL(clicked()), this, SIGNAL(historyClicked()));
    connect(ui->stakingButton, SIGNAL(toggled(bool)), this, SLOT(toggleStaking(bool)));

    // Refresh the staking status independently of balance changes, as the
    // search interval is updated by the staking thread.
    stakingTimer = new QTimer(this);
    connect(stakingTimer, SIGNAL(timeout()), this, SLOT(updateStakingStatus()));
    stakingTimer->start(STAKING_REFRESH_MS);

    // start with displaying the "out of sync" warnings
    showOutOfSyncWarning(true);
    updateStakingStatus();
}

void OverviewPage::handleTransactionClicked(const QModelIndex &index)
{
    if(filter)
        Q_EMIT transactionClicked(filter->mapToSource(index));
}

void OverviewPage::handleOutOfSyncWarningClicks()
{
    Q_EMIT outOfSyncWarningClicked();
}

OverviewPage::~OverviewPage()
{
    delete ui;
}

void OverviewPage::setBalance(const CAmount& balance, const CAmount& unconfirmedBalance, const CAmount& immatureBalance, const CAmount& stake, const CAmount& watchOnlyBalance, const CAmount& watchUnconfBalance, const CAmount& watchImmatureBalance, const CAmount& watchOnlyStake)
{
    int unit = walletModel->getOptionsModel()->getDisplayUnit();
    currentBalance = balance;
    currentUnconfirmedBalance = unconfirmedBalance;
    currentImmatureBalance = immatureBalance;
    currentStake = stake;
    currentWatchOnlyBalance = watchOnlyBalance;
    currentWatchUnconfBalance = watchUnconfBalance;
    currentWatchImmatureBalance = watchImmatureBalance;
    currentWatchOnlyStake = watchOnlyStake;
    ui->labelBalance->setText(BitcoinUnits::formatWithUnit(unit, balance, false, BitcoinUnits::separatorAlways));
    ui->labelUnconfirmed->setText(BitcoinUnits::formatWithUnit(unit, unconfirmedBalance, false, BitcoinUnits::separatorAlways));
    ui->labelImmature->setText(BitcoinUnits::formatWithUnit(unit, immatureBalance, false, BitcoinUnits::separatorAlways));
    ui->labelStake->setText(BitcoinUnits::formatWithUnit(unit, stake, false, BitcoinUnits::separatorAlways));
    ui->labelTotal->setText(BitcoinUnits::formatWithUnit(unit, balance + unconfirmedBalance + immatureBalance + stake, false, BitcoinUnits::separatorAlways));
    ui->labelWatchAvailable->setText(BitcoinUnits::formatWithUnit(unit, watchOnlyBalance, false, BitcoinUnits::separatorAlways));
    ui->labelWatchPending->setText(BitcoinUnits::formatWithUnit(unit, watchUnconfBalance, false, BitcoinUnits::separatorAlways));
    ui->labelWatchImmature->setText(BitcoinUnits::formatWithUnit(unit, watchImmatureBalance, false, BitcoinUnits::separatorAlways));
    ui->labelWatchStake->setText(BitcoinUnits::formatWithUnit(unit, watchOnlyStake, false, BitcoinUnits::separatorAlways));
    ui->labelWatchTotal->setText(BitcoinUnits::formatWithUnit(unit, watchOnlyBalance + watchUnconfBalance + watchImmatureBalance + watchOnlyStake, false, BitcoinUnits::separatorAlways));

    // only show immature (newly mined) balance if it's non-zero, so as not to complicate things
    // for the non-mining users
    bool showImmature = immatureBalance != 0;
    bool showStake = stake != 0;
    bool showWatchOnlyImmature = watchImmatureBalance != 0;
    bool showWatchOnlyStake = watchOnlyStake != 0;

    // for symmetry reasons also show immature label when the watch-only one is shown
    ui->labelImmature->setVisible(showImmature || showWatchOnlyImmature);
    ui->labelImmatureText->setVisible(showImmature || showWatchOnlyImmature);
    ui->labelWatchImmature->setVisible(showWatchOnlyImmature); // show watch-only immature balance
    ui->labelStake->setVisible(showStake || showWatchOnlyStake);
    ui->labelStakeText->setVisible(showStake || showWatchOnlyStake);
    ui->labelWatchStake->setVisible(showWatchOnlyStake); // show watch-only stake balance

}

// show/hide watch-only labels
void OverviewPage::updateWatchOnlyLabels(bool showWatchOnly)
{
    ui->labelSpendable->setVisible(showWatchOnly);      // show spendable label (only when watch-only is active)
    ui->labelWatchonly->setVisible(showWatchOnly);      // show watch-only label
    ui->lineWatchBalance->setVisible(showWatchOnly);    // show watch-only balance separator line
    ui->labelWatchAvailable->setVisible(showWatchOnly); // show watch-only available balance
    ui->labelWatchPending->setVisible(showWatchOnly);   // show watch-only pending balance
    ui->labelWatchTotal->setVisible(showWatchOnly);     // show watch-only total balance

    if (!showWatchOnly)
    {
        ui->labelWatchImmature->hide();
        ui->labelWatchStake->hide();
    }
}

void OverviewPage::setClientModel(ClientModel *model)
{
    this->clientModel = model;
    if(model)
    {
        // Show warning if this is a prerelease version
        connect(model, SIGNAL(alertsChanged(QString)), this, SLOT(updateAlerts(QString)));
        updateAlerts(model->getStatusBarWarnings());
    }
}

void OverviewPage::setWalletModel(WalletModel *model)
{
    this->walletModel = model;
    if(model && model->getOptionsModel())
    {
        // Set up transaction list
        filter.reset(new TransactionFilterProxy());
        filter->setSourceModel(model->getTransactionTableModel());
        filter->setLimit(NUM_ITEMS);
        filter->setDynamicSortFilter(true);
        filter->setSortRole(Qt::EditRole);
        filter->setShowInactive(false);
        filter->sort(TransactionTableModel::Date, Qt::DescendingOrder);

        connect(filter.get(), SIGNAL(rowsInserted(QModelIndex,int,int)), this, SLOT(updateActivityPlaceholder()));
        connect(filter.get(), SIGNAL(rowsRemoved(QModelIndex,int,int)), this, SLOT(updateActivityPlaceholder()));
        connect(filter.get(), SIGNAL(modelReset()), this, SLOT(updateActivityPlaceholder()));
        connect(filter.get(), SIGNAL(layoutChanged()), this, SLOT(updateActivityPlaceholder()));

        ui->listTransactions->setModel(filter.get());
        ui->listTransactions->setModelColumn(TransactionTableModel::ToAddress);
        updateActivityPlaceholder();

        // Keep up to date with wallet
        setBalance(model->getBalance(), model->getUnconfirmedBalance(), model->getImmatureBalance(), model->getStake(),
                           model->getWatchBalance(), model->getWatchUnconfirmedBalance(), model->getWatchImmatureBalance(), model->getWatchStake());
        connect(model, SIGNAL(balanceChanged(CAmount,CAmount,CAmount,CAmount,CAmount,CAmount,CAmount,CAmount)), this, SLOT(setBalance(CAmount,CAmount,CAmount,CAmount,CAmount,CAmount,CAmount,CAmount)));

        connect(model->getOptionsModel(), SIGNAL(displayUnitChanged(int)), this, SLOT(updateDisplayUnit()));

        updateWatchOnlyLabels(model->haveWatchOnly());
        connect(model, SIGNAL(notifyWatchonlyChanged(bool)), this, SLOT(updateWatchOnlyLabels(bool)));

        connect(model, SIGNAL(stakingStatusChanged(bool)), this, SLOT(updateStakingControls(bool)));

        // Restore the user's staking preference, but never override an explicit
        // -staking=0 on the command line.
        if (model->isStakingAllowed())
        {
            QSettings settings;
            if (settings.contains("fStakingEnabled"))
            {
                model->setStakingEnabled(settings.value("fStakingEnabled", false).toBool());
            }
        }

        updateStakingStatus();
    }

    // update the display unit, to not use the default ("BTC")
    updateDisplayUnit();
}

void OverviewPage::updateDisplayUnit()
{
    if(walletModel && walletModel->getOptionsModel())
    {
        if(currentBalance != -1)
        	 setBalance(currentBalance, currentUnconfirmedBalance, currentImmatureBalance, currentStake,
        	 currentWatchOnlyBalance, currentWatchUnconfBalance, currentWatchImmatureBalance, currentWatchOnlyStake);

        // Update txdelegate->unit with the current unit
        txdelegate->unit = walletModel->getOptionsModel()->getDisplayUnit();

        ui->listTransactions->update();
    }
}

void OverviewPage::updateAlerts(const QString &warnings)
{
    this->ui->labelAlerts->setVisible(!warnings.isEmpty());
    this->ui->labelAlerts->setText(warnings);
}

void OverviewPage::showOutOfSyncWarning(bool fShow)
{
    ui->syncWarning->setVisible(fShow);
}

void OverviewPage::updateActivityPlaceholder()
{
    bool empty = !filter || filter->rowCount() == 0;
    ui->emptyActivity->setVisible(empty);
}

void OverviewPage::updateStakingControls(bool enabled)
{
    Q_UNUSED(enabled);
    updateStakingStatus();
}

void OverviewPage::toggleStaking(bool checked)
{
    if (updatingStakingButton)
        return;

    if (!walletModel)
    {
        updatingStakingButton = true;
        ui->stakingButton->setChecked(false);
        updatingStakingButton = false;
        return;
    }

    // Enabling staking requires the private keys, so ask for the passphrase
    // and unlock for staking only when the wallet is encrypted and locked.
    if (checked && walletModel->getEncryptionStatus() == WalletModel::Locked)
    {
        AskPassphraseDialog dlg(AskPassphraseDialog::UnlockStaking, this);
        dlg.setModel(walletModel);
        if (dlg.exec() != QDialog::Accepted || walletModel->getEncryptionStatus() == WalletModel::Locked)
        {
            updatingStakingButton = true;
            ui->stakingButton->setChecked(false);
            updatingStakingButton = false;
            updateStakingStatus();
            return;
        }
    }

    walletModel->setStakingEnabled(checked);
    if (walletModel->isStakingEnabled() != checked)
    {
        // Refused (for example because of -staking=0): reflect the real state.
        updateStakingStatus();
        return;
    }

    QSettings settings;
    settings.setValue("fStakingEnabled", checked);
    updateStakingStatus();
}

void OverviewPage::updateStakingStatus()
{
    if (!walletModel)
        return;

    const bool allowed = walletModel->isStakingAllowed();
    const bool enabled = allowed && walletModel->isStakingEnabled();
    const bool active = walletModel->isStakingActive();
    const bool locked = walletModel->getEncryptionStatus() == WalletModel::Locked;
    const uint64_t weight = walletModel->getStakeWeight();
    const uint64_t netWeight = walletModel->getNetworkStakeWeight();
    const int64_t interval = walletModel->getStakingSearchInterval();

    updatingStakingButton = true;
    ui->stakingButton->setChecked(enabled);
    updatingStakingButton = false;

    if (!allowed)
    {
        ui->stakingButton->setEnabled(false);
        ui->stakingButton->setText(tr("Staking unavailable"));
        ui->stakingButton->setToolTip(tr("Staking was disabled at startup with the -staking=0 option."));
        ui->stakingStatusLabel->setText(tr("Staking is disabled by the -staking=0 startup option."));
        ui->stakingDetailLabel->setText(QString());
        return;
    }

    ui->stakingButton->setEnabled(true);
    ui->stakingButton->setText(enabled ? tr("Stop staking") : tr("Enable staking"));
    ui->stakingButton->setToolTip(enabled
        ? tr("Staking is enabled. Click to stop generating proof-of-stake blocks.")
        : tr("Turn proof-of-stake block generation on or off."));

    if (!enabled)
    {
        ui->stakingStatusLabel->setText(tr("Staking is disabled. Enable it to start earning rewards."));
    }
    else if (locked)
    {
        ui->stakingStatusLabel->setText(tr("Staking is enabled but the wallet is locked. Unlock it to start staking."));
    }
    else if (active)
    {
        ui->stakingStatusLabel->setText(tr("Staking is active. Your wallet is looking for a proof-of-stake block."));
    }
    else if (weight == 0)
    {
        ui->stakingStatusLabel->setText(tr("Staking is enabled, but there are no mature coins available."));
    }
    else if (interval == 0 && clientModel && clientModel->getNumConnections() == 0)
    {
        ui->stakingStatusLabel->setText(tr("Staking is enabled and waiting for peers."));
    }
    else if (interval == 0)
    {
        ui->stakingStatusLabel->setText(tr("Staking is enabled and waiting for the next search round."));
    }
    else
    {
        ui->stakingStatusLabel->setText(tr("Staking is enabled and searching for a block."));
    }

    QString detail;
    if (weight > 0)
    {
        detail = tr("Your weight: %1").arg(QString::number((double)weight / COIN, 'f', 2));
        if (netWeight > 0)
            detail += tr(" | Network weight: %1").arg(QString::number((double)netWeight / COIN, 'f', 2));
    }
    else
    {
        detail = tr("Your weight: 0");
    }

    if (enabled && active && weight > 0 && netWeight > 0)
    {
        const int64_t targetSpacing = Params().GetConsensus().nTargetSpacing;
        const uint64_t expectedSeconds = (uint64_t)targetSpacing * netWeight / weight;
        QString timeText;
        if (expectedSeconds < 60)
            timeText = tr("%1 seconds").arg(expectedSeconds);
        else if (expectedSeconds < 3600)
            timeText = tr("%1 minutes").arg(expectedSeconds / 60);
        else if (expectedSeconds < 86400)
            timeText = tr("%1 hours").arg(expectedSeconds / 3600);
        else
            timeText = tr("%1 days").arg(expectedSeconds / 86400);
        detail += tr(" | Expected reward: ~%1").arg(timeText);
    }

    ui->stakingDetailLabel->setText(detail);
}
