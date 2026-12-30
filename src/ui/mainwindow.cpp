/*
    LANShare - LAN file transfer.
    Copyright (C) 2016 Abdul Aris R. <abdularisrahmanudin10@gmail.com>

    This program is free software: you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation, either version 3 of the License, or
    (at your option) any later version.

    This program is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

#include <QDesktopServices>
#include <QProgressBar>
#include <QFileDialog>
#include <QMessageBox>
#include <QMenu>
#include <QToolButton>
#include <QCloseEvent>
#include <QtDebug>
#include <QListView>
#include <QTreeView>
#include <QTableView>
#include <QHeaderView>
#include <QAbstractItemView>
#include <QApplication>
#include <QFrame>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QLabel>
#include <QSizePolicy>

#include "mainwindow.h"
#include "ui_mainwindow.h"

#include "receiverselectordialog.h"
#include "settingsdialog.h"
#include "settings.h"
#include "aboutdialog.h"
#include "util.h"
#include "theme.h"
#include "transfer/sender.h"
#include "transfer/receiver.h"

MainWindow::MainWindow(QWidget *parent) :
    QMainWindow(parent),
    ui(new Ui::MainWindow)
{
    ui->setupUi(this);
    mDarkMode = Theme::isDark();
    setupActions();
    setupSystrayIcon();
    setWindowTitle(PROGRAM_NAME);

    mBroadcaster = new DeviceBroadcaster(this);
    mBroadcaster->start();
    mSenderModel = new TransferTableModel(this);
    mReceiverModel = new TransferTableModel(this);
    mDeviceModel = new DeviceListModel(mBroadcaster, this);
    mTransServer = new TransferServer(mDeviceModel, this);

//    mSenderModel->setHeaderData((int) TransferTableModel::Column::Peer, Qt::Horizontal, tr("Receiver"));
//    mReceiverModel->setHeaderData((int) TransferTableModel::Column::Peer, Qt::Horizontal, tr("Sender"));

    ui->senderTableView->setModel(mSenderModel);
    ui->receiverTableView->setModel(mReceiverModel);

    setupTransferView(ui->senderTableView);
    setupTransferView(ui->receiverTableView);
    setupSectionCards();

    ui->uploadsHeader->setProperty("header", true);
    ui->downloadsHeader->setProperty("header", true);
    ui->uploadsIcon->setProperty("dim", true);
    ui->downloadsIcon->setProperty("dim", true);

    setMinimumSize(820, 600);

    connectSignals();
    const bool listening = mTransServer->listen();
    setupHeader(listening);
}

void MainWindow::setupTransferView(QTableView* view)
{
    view->setAlternatingRowColors(true);
    view->setShowGrid(false);
    view->setSelectionBehavior(QAbstractItemView::SelectRows);
    view->setSelectionMode(QAbstractItemView::SingleSelection);
    view->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    view->verticalHeader()->setDefaultSectionSize(34);
    view->verticalHeader()->setMinimumSectionSize(34);

    QHeaderView* header = view->horizontalHeader();
    header->setStretchLastSection(false);
    header->setSectionResizeMode((int)TransferTableModel::Column::Peer, QHeaderView::ResizeToContents);
    header->setSectionResizeMode((int)TransferTableModel::Column::FileName, QHeaderView::Stretch);
    header->setSectionResizeMode((int)TransferTableModel::Column::FileSize, QHeaderView::ResizeToContents);
    header->setSectionResizeMode((int)TransferTableModel::Column::State, QHeaderView::ResizeToContents);
    header->setSectionResizeMode((int)TransferTableModel::Column::Progress, QHeaderView::Fixed);
    view->setColumnWidth((int)TransferTableModel::Column::Progress, 170);
}

MainWindow::~MainWindow()
{
    delete ui;
}

/*
 * Sebelum ditutup, check apakah masih terdapat proses trasfer
 * yg berlangsung, (Sending atau Receiving)
 */
void MainWindow::closeEvent(QCloseEvent *event)
{
    if (mSystrayIcon && mSystrayIcon->isVisible() && !mForceQuit) {
        setMainWindowVisibility(false);
        event->ignore();
        return;
    }

    auto checkTransferState = [](Transfer* t) {
        if (!t)
            return false;
        TransferState state = t->getTransferInfo()->getState();
        return state == TransferState::Paused ||
                state == TransferState::Transfering ||
                state == TransferState::Waiting;
    };

    auto checkTransferModel = [&](TransferTableModel* model) {
        int count = model->rowCount();
        for (int i = 0; i < count; i++) {
            Transfer* t = model->getTransfer(i);
            if (checkTransferState(t)) {
                return true;
            }
        }

        return false;
    };

    bool needToConfirm = checkTransferModel(mSenderModel);
    if (!needToConfirm)
        needToConfirm = checkTransferModel(mReceiverModel);

    if (needToConfirm) {
        QMessageBox::StandardButton ret =
                QMessageBox::question(this, tr("Confirm close"),
                                      tr("You are about to close & abort all transfers. Do you want to continue?"));
        if (ret == QMessageBox::No) {
            event->ignore();
            mForceQuit = false;
            return;
        }
    }

    event->accept();
    qApp->quit();
}

void MainWindow::setMainWindowVisibility(bool visible)
{
    if (visible) {
        showNormal();
        setWindowState(Qt::WindowNoState);
        qApp->processEvents();
        setWindowState(Qt::WindowActive);
        qApp->processEvents();
        qApp->setActiveWindow(this);
        qApp->processEvents();
    }
    else {
        hide();
    }
}

void MainWindow::connectSignals()
{
    connect(mTransServer, &TransferServer::newReceiverAdded, this, &MainWindow::onNewReceiverAdded);

    QItemSelectionModel* senderSel = ui->senderTableView->selectionModel();
    connect(senderSel, &QItemSelectionModel::selectionChanged,
            this, &MainWindow::onSenderTableSelectionChanged);

    QItemSelectionModel* receiverSel = ui->receiverTableView->selectionModel();
    connect(receiverSel, &QItemSelectionModel::selectionChanged,
            this, &MainWindow::onReceiverTableSelectionChanged);
}

void MainWindow::sendFile(const QString& folderName, const QString &filePath, const Device &receiver)
{
    Sender* sender = new Sender(receiver, folderName, filePath, this);
    if (!sender->start()) {
        QMessageBox::warning(this, tr("Send failed"),
                             tr("Cannot open file:\n%1").arg(filePath));
        sender->deleteLater();
        return;
    }
    mSenderModel->insertTransfer(sender);
    QModelIndex progressIdx = mSenderModel->index(0, (int)TransferTableModel::Column::Progress);

    /*
     * tambah progress bar pada item transfer
     */
    QProgressBar* progress = new QProgressBar();
    connect(sender->getTransferInfo(), &TransferInfo::progressChanged, progress, &QProgressBar::setValue);

    ui->senderTableView->setIndexWidget(progressIdx, progress);
    ui->senderTableView->scrollToTop();
}

void MainWindow::selectReceiversAndSendTheFiles(QVector<QPair<QString, QString> > dirNameAndFullPath)
{
    ReceiverSelectorDialog dialog(mDeviceModel);
    if (dialog.exec() == QDialog::Accepted) {
        QVector<Device> receivers = dialog.getSelectedDevices();
        for (const Device& receiver : receivers) {
            if (receiver.isValid()) {

                /*
                 * Memastikan bahwa device/kompuer ini terdaftar di penerima
                 * Just to make sure.
                 */
                mBroadcaster->sendBroadcast();
                for (const auto& p : dirNameAndFullPath) {
                    sendFile(p.first, p.second, receiver);
                }

            }
        }
    }
}

void MainWindow::onShowMainWindowTriggered()
{
    setMainWindowVisibility(true);
}

void MainWindow::onSendFilesActionTriggered()
{
    QStringList fileNames = QFileDialog::getOpenFileNames(this, tr("Select files"));
    if (fileNames.size() <= 0)
        return;

    QVector<QPair<QString, QString> > pairs;
    for (const auto& fName : fileNames)
        pairs.push_back( QPair<QString, QString>("", fName) );

    selectReceiversAndSendTheFiles(pairs);
}

void MainWindow::onSendFolderActionTriggered()
{
    QStringList dirs;
    QFileDialog fDialog(this);
    fDialog.setOption(QFileDialog::DontUseNativeDialog, true);
    fDialog.setFileMode(QFileDialog::Directory);
    fDialog.setOption(QFileDialog::ShowDirsOnly);

    /*
     * Enable multiple foder selection
     */
    QListView* lView = fDialog.findChild<QListView*>("listView");
    if (lView)
        lView->setSelectionMode(QAbstractItemView::ExtendedSelection);
    QTreeView* tView = fDialog.findChild<QTreeView*>("treeView");
    if (tView)
        tView->setSelectionMode(QAbstractItemView::ExtendedSelection);

    if (!fDialog.exec()) {
        return;
    }

    /*
     * Iterate through all selected folders
     */
    QVector< QPair<QString, QString> > pairs;
    dirs = fDialog.selectedFiles();
    for (const auto& dirName : dirs) {

        QDir dir(dirName);
        QVector< QPair<QString, QString> > ps =
                Util::getInnerDirNameAndFullFilePath(dir, dir.dirName());
        pairs.append(ps);
    }

    selectReceiversAndSendTheFiles(pairs);
}

void MainWindow::onSettingsActionTriggered()
{
    SettingsDialog dialog;
    dialog.exec();
}

void MainWindow::onAboutActionTriggered()
{
    AboutDialog dialog;
    dialog.exec();
}

void MainWindow::onNewReceiverAdded(Receiver *rec)
{
    QProgressBar* progress = new QProgressBar();
    connect(rec->getTransferInfo(), &TransferInfo::progressChanged, progress, &QProgressBar::setValue);
    mReceiverModel->insertTransfer(rec);
    QModelIndex progressIdx = mReceiverModel->index(0, (int)TransferTableModel::Column::Progress);

    ui->receiverTableView->setIndexWidget(progressIdx, progress);
    ui->receiverTableView->scrollToTop();
}

void MainWindow::onSenderTableSelectionChanged(const QItemSelection &selected, const QItemSelection &deselected)
{
    if (selected.size() > 0) {

        QModelIndex first = selected.indexes().first();
        if (first.isValid()) {
            TransferInfo* ti = mSenderModel->getTransferInfo(first.row());
            if (ti) {
                ui->resumeSenderBtn->setEnabled(ti->canResume());
                ui->pauseSenderBtn->setEnabled(ti->canPause());
                ui->cancelSenderBtn->setEnabled(ti->canCancel());

                connect(ti, &TransferInfo::stateChanged, this, &MainWindow::onSelectedSenderStateChanged);
            }
        }

    }

    if (deselected.size() > 0) {

        QModelIndex first = deselected.indexes().first();
        if (first.isValid()) {
            TransferInfo* ti = mSenderModel->getTransferInfo(first.row());
            if (ti)
                disconnect(ti, &TransferInfo::stateChanged, this, &MainWindow::onSelectedSenderStateChanged);
        }

    }
}

void MainWindow::onSenderTableDoubleClicked(const QModelIndex& index)
{
    Q_UNUSED(index);
    openSenderFileInCurrentIndex();
}

void MainWindow::onSenderClearClicked()
{
    mSenderModel->clearCompleted();
}

void MainWindow::onSenderCancelClicked()
{
    QModelIndex currIndex = ui->senderTableView->currentIndex();
    if (currIndex.isValid()) {
        Transfer* sender = mSenderModel->getTransfer(currIndex.row());
        if (sender)
            sender->cancel();
    }
}

void MainWindow::onSenderPauseClicked()
{
    QModelIndex currIndex = ui->senderTableView->currentIndex();
    if (currIndex.isValid()) {
        Transfer* sender = mSenderModel->getTransfer(currIndex.row());
        if (sender)
            sender->pause();
    }
}

void MainWindow::onSenderResumeClicked()
{
    QModelIndex currIndex = ui->senderTableView->currentIndex();
    if (currIndex.isValid()) {
        Transfer* sender = mSenderModel->getTransfer(currIndex.row());
        if (sender)
            sender->resume();
    }
}


void MainWindow::onReceiverTableDoubleClicked(const QModelIndex& index)
{
    if (index.isValid()) {
        TransferInfo* ti = mReceiverModel->getTransferInfo(index.row());
        if (ti && ti->getState() == TransferState::Finish)
            openReceiverFileInCurrentIndex();
    }
}

void MainWindow::onReceiverClearClicked()
{
    mReceiverModel->clearCompleted();
}

void MainWindow::onReceiverTableSelectionChanged(const QItemSelection &selected, const QItemSelection &deselected)
{
    if (selected.size() > 0) {

        QModelIndex first = selected.indexes().first();
        if (first.isValid()) {
            TransferInfo* ti = mReceiverModel->getTransferInfo(first.row());
            if (ti) {
                ui->resumeReceiverBtn->setEnabled(ti->canResume());
                ui->pauseReceiverBtn->setEnabled(ti->canPause());
                ui->cancelReceiverBtn->setEnabled(ti->canCancel());

                connect(ti, &TransferInfo::stateChanged, this, &MainWindow::onSelectedReceiverStateChanged);
            }
        }

    }

    if (deselected.size() > 0) {

        QModelIndex first = deselected.indexes().first();
        if (first.isValid()) {
            TransferInfo* ti = mReceiverModel->getTransferInfo(first.row());
            if (ti)
                disconnect(ti, &TransferInfo::stateChanged, this, &MainWindow::onSelectedReceiverStateChanged);
        }

    }
}

void MainWindow::onReceiverCancelClicked()
{
    QModelIndex currIndex = ui->receiverTableView->currentIndex();
    if (currIndex.isValid()) {
        Transfer* rec = mReceiverModel->getTransfer(currIndex.row());
        if (rec)
            rec->cancel();
    }
}

void MainWindow::onReceiverPauseClicked()
{
    QModelIndex currIndex = ui->receiverTableView->currentIndex();
    if (currIndex.isValid()) {
        Transfer* rec = mReceiverModel->getTransfer(currIndex.row());
        if (rec)
            rec->pause();
    }
}

void MainWindow::onReceiverResumeClicked()
{
    QModelIndex currIndex = ui->receiverTableView->currentIndex();
    if (currIndex.isValid()) {
        Transfer* rec = mReceiverModel->getTransfer(currIndex.row());
        if (rec)
            rec->resume();
    }
}

void MainWindow::onSenderTableContextMenuRequested(const QPoint& pos)
{
    QModelIndex currIndex = ui->senderTableView->indexAt(pos);
    QMenu contextMenu;

    if (currIndex.isValid()) {
        TransferInfo* ti = mSenderModel->getTransferInfo(currIndex.row());
        if (!ti)
            return;
        TransferState state = ti->getState();
        bool enableRemove = state == TransferState::Finish ||
                            state == TransferState::Cancelled ||
                            state == TransferState::Disconnected ||
                            state == TransferState::Idle;

        mSenderRemoveAction->setEnabled(enableRemove);
        mSenderPauseAction->setEnabled(ti->canPause());
        mSenderResumeAction->setEnabled(ti->canResume());
        mSenderCancelAction->setEnabled(ti->canCancel());

        contextMenu.addAction(mSenderOpenAction);
        contextMenu.addAction(mSenderOpenFolderAction);
        contextMenu.addSeparator();
        contextMenu.addAction(mSendFilesAction);
        contextMenu.addAction(mSendFolderAction);
        contextMenu.addSeparator();
        contextMenu.addAction(mSenderRemoveAction);
        contextMenu.addAction(mSenderClearAction);
        contextMenu.addSeparator();
        contextMenu.addAction(mSenderPauseAction);
        contextMenu.addAction(mSenderResumeAction);
        contextMenu.addAction(mSenderCancelAction);
    }
    else {
        contextMenu.addAction(mSendFilesAction);
        contextMenu.addAction(mSendFolderAction);
        contextMenu.addSeparator();
        contextMenu.addAction(mSenderClearAction);
    }

    QPoint globPos = ui->senderTableView->mapToGlobal(pos);
    contextMenu.exec(globPos);
}

void MainWindow::onReceiverTableContextMenuRequested(const QPoint& pos)
{
    QModelIndex currIndex = ui->receiverTableView->indexAt(pos);
    QMenu contextMenu;

    if (currIndex.isValid()) {
        TransferInfo* ti = mReceiverModel->getTransferInfo(currIndex.row());
        if (!ti)
            return;
        TransferState state = ti->getState();
        bool enableFileMenu = state == TransferState::Finish;
        bool enableRemove = state == TransferState::Finish ||
                            state == TransferState::Cancelled ||
                            state == TransferState::Disconnected ||
                            state == TransferState::Idle;

        mRecOpenAction->setEnabled(enableFileMenu);
        mRecOpenFolderAction->setEnabled(enableFileMenu);
        mRecRemoveAction->setEnabled(enableFileMenu || enableRemove);
        mRecDeleteAction->setEnabled(enableFileMenu);
        mRecPauseAction->setEnabled(ti->canPause());
        mRecResumeAction->setEnabled(ti->canResume());
        mRecCancelAction->setEnabled(ti->canCancel());

        contextMenu.addAction(mRecOpenAction);
        contextMenu.addAction(mRecOpenFolderAction);
        contextMenu.addAction(mRecRemoveAction);
        contextMenu.addAction(mRecDeleteAction);
        contextMenu.addAction(mRecClearAction);
        contextMenu.addSeparator();
        contextMenu.addAction(mRecPauseAction);
        contextMenu.addAction(mRecResumeAction);
        contextMenu.addAction(mRecCancelAction);
    }
    else {
        contextMenu.addAction(mRecClearAction);
    }

    QPoint globPos = ui->receiverTableView->mapToGlobal(pos);
    contextMenu.exec(globPos);
}

void MainWindow::openSenderFileInCurrentIndex()
{
    QModelIndex currIndex = ui->senderTableView->currentIndex();
    if (!currIndex.isValid())
        return;
    QModelIndex fileNameIndex = mSenderModel->index(currIndex.row(), (int)TransferTableModel::Column::FileName);
    QString fileName = mSenderModel->data(fileNameIndex).toString();

    QDesktopServices::openUrl(QUrl::fromLocalFile(fileName));
}

void MainWindow::openSenderFolderInCurrentIndex()
{
    QModelIndex currIndex = ui->senderTableView->currentIndex();
    if (!currIndex.isValid())
        return;
    QModelIndex fileNameIndex = mSenderModel->index(currIndex.row(), (int)TransferTableModel::Column::FileName);
    QString dir = QFileInfo(mSenderModel->data(fileNameIndex).toString()).absoluteDir().absolutePath();

    QDesktopServices::openUrl(QUrl::fromLocalFile(dir));
}

void MainWindow::removeSenderItemInCurrentIndex()
{
    QModelIndex currIndex = ui->senderTableView->currentIndex();
    if (!currIndex.isValid())
        return;
    mSenderModel->removeTransfer(currIndex.row());
}

void MainWindow::openReceiverFileInCurrentIndex()
{
    QModelIndex currIndex = ui->receiverTableView->currentIndex();
    if (!currIndex.isValid())
        return;
    QModelIndex fileNameIndex = mReceiverModel->index(currIndex.row(), (int)TransferTableModel::Column::FileName);
    QString fileName = mReceiverModel->data(fileNameIndex).toString();

    QDesktopServices::openUrl(QUrl::fromLocalFile(fileName));
}

void MainWindow::openReceiverFolderInCurrentIndex()
{
    QModelIndex currIndex = ui->receiverTableView->currentIndex();
    if (!currIndex.isValid())
        return;
    QModelIndex fileNameIndex = mReceiverModel->index(currIndex.row(), (int)TransferTableModel::Column::FileName);
    QString dir = QFileInfo(mReceiverModel->data(fileNameIndex).toString()).absoluteDir().absolutePath();

    QDesktopServices::openUrl(QUrl::fromLocalFile(dir));
}

void MainWindow::removeReceiverItemInCurrentIndex()
{
    QModelIndex currIndex = ui->receiverTableView->currentIndex();
    if (!currIndex.isValid())
        return;
    mReceiverModel->removeTransfer(currIndex.row());
}

void MainWindow::deleteReceiverFileInCurrentIndex()
{
    QModelIndex currIndex = ui->receiverTableView->currentIndex();
    if (!currIndex.isValid())
        return;
    QModelIndex fileNameIndex = mReceiverModel->index(currIndex.row(), (int)TransferTableModel::Column::FileName);
    QString fileName = mReceiverModel->data(fileNameIndex).toString();

    QString str = tr("Are you sure you want to delete this file from disk?<br><br><b>%1</b>")
                  .arg(fileName.toHtmlEscaped());
    QMessageBox::StandardButton ret = QMessageBox::question(this, tr("Delete file"), str,
                                                            QMessageBox::Yes | QMessageBox::No,
                                                            QMessageBox::No);
    if (ret == QMessageBox::Yes) {
        if (QFile::exists(fileName) && !QFile::remove(fileName)) {
            QMessageBox::warning(this, tr("Delete file"),
                                 tr("Cannot delete file:\n%1").arg(fileName.toHtmlEscaped()));
            return;
        }
        mReceiverModel->removeTransfer(currIndex.row());
    }
}

void MainWindow::onSelectedSenderStateChanged(TransferState state)
{
    ui->resumeSenderBtn->setEnabled(state == TransferState::Paused);
    ui->pauseSenderBtn->setEnabled(state == TransferState::Transfering || state == TransferState::Waiting);
    ui->cancelSenderBtn->setEnabled(state == TransferState::Transfering || state == TransferState::Waiting ||
                                    state == TransferState::Paused);
}

void MainWindow::onSelectedReceiverStateChanged(TransferState state)
{
    ui->resumeReceiverBtn->setEnabled(state == TransferState::Paused);
    ui->pauseReceiverBtn->setEnabled(state == TransferState::Transfering || state == TransferState::Waiting);
    ui->cancelReceiverBtn->setEnabled(state == TransferState::Transfering || state == TransferState::Waiting ||
                                    state == TransferState::Paused);
}

void MainWindow::quitApp()
{
    mForceQuit = true;
    close();
}

void MainWindow::setupHeader(bool listening)
{
    ui->mainToolBar->hide();

    QFrame* header = new QFrame(this);
    header->setObjectName("appHeader");
    header->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);

    QVBoxLayout* headerLayout = new QVBoxLayout(header);
    headerLayout->setContentsMargins(16, 14, 16, 14);
    headerLayout->setSpacing(12);

    QHBoxLayout* identityLayout = new QHBoxLayout;
    identityLayout->setSpacing(12);

    QLabel* iconLabel = new QLabel(header);
    iconLabel->setPixmap(QIcon(":/img/icon.png").pixmap(40, 40));
    iconLabel->setFixedSize(42, 42);
    iconLabel->setScaledContents(true);
    identityLayout->addWidget(iconLabel);

    QVBoxLayout* titleLayout = new QVBoxLayout;
    titleLayout->setSpacing(2);
    QLabel* titleLabel = new QLabel(PROGRAM_NAME, header);
    titleLabel->setProperty("appTitle", true);
    QLabel* subtitleLabel = new QLabel(Settings::instance()->getDeviceName(), header);
    subtitleLabel->setProperty("appSubtitle", true);
    titleLayout->addWidget(titleLabel);
    titleLayout->addWidget(subtitleLabel);
    identityLayout->addLayout(titleLayout);
    identityLayout->addStretch(1);

    mConnectionStatus = new QLabel(listening ? tr("LAN ready") : tr("Server unavailable"), header);
    mConnectionStatus->setProperty("status", listening ? "ready" : "error");
    mConnectionStatus->setToolTip(listening ? tr("Transfer server is listening") :
                                               tr("Transfer server could not be started"));
    identityLayout->addWidget(mConnectionStatus);

    mThemeButton = new QToolButton(header);
    mThemeButton->setProperty("headerAction", true);
    mThemeButton->setCursor(Qt::PointingHandCursor);
    connect(mThemeButton, &QToolButton::clicked, this, &MainWindow::toggleTheme);
    identityLayout->addWidget(mThemeButton);
    headerLayout->addLayout(identityLayout);

    QHBoxLayout* actionsLayout = new QHBoxLayout;
    actionsLayout->setSpacing(8);

    QToolButton* sendFilesButton = new QToolButton(header);
    sendFilesButton->setDefaultAction(mSendFilesAction);
    sendFilesButton->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    sendFilesButton->setIconSize(QSize(20, 20));
    sendFilesButton->setProperty("primary", true);
    sendFilesButton->setCursor(Qt::PointingHandCursor);
    sendFilesButton->setMinimumHeight(38);
    sendFilesButton->setToolTip(tr("Send files to a device on your local network"));
    actionsLayout->addWidget(sendFilesButton);

    QToolButton* sendFolderButton = new QToolButton(header);
    sendFolderButton->setDefaultAction(mSendFolderAction);
    sendFolderButton->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    sendFolderButton->setIconSize(QSize(20, 20));
    sendFolderButton->setProperty("secondary", true);
    sendFolderButton->setCursor(Qt::PointingHandCursor);
    sendFolderButton->setMinimumHeight(38);
    sendFolderButton->setToolTip(tr("Send a folder to a device on your local network"));
    actionsLayout->addWidget(sendFolderButton);

    actionsLayout->addStretch(1);

    QToolButton* settingsButton = new QToolButton(header);
    settingsButton->setDefaultAction(mSettingsAction);
    settingsButton->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    settingsButton->setIconSize(QSize(20, 20));
    settingsButton->setProperty("headerAction", true);
    settingsButton->setCursor(Qt::PointingHandCursor);
    actionsLayout->addWidget(settingsButton);

    QMenu* aboutMenu = new QMenu(header);
    aboutMenu->addAction(mAboutAction);
    aboutMenu->addAction(mAboutQtAction);

    QToolButton* aboutButton = new QToolButton(header);
    aboutButton->setText(tr("About"));
    aboutButton->setToolTip(tr("About this program"));
    aboutButton->setIcon(QIcon(":/img/about.png"));
    aboutButton->setIconSize(QSize(20, 20));
    aboutButton->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    aboutButton->setMenu(aboutMenu);
    aboutButton->setPopupMode(QToolButton::InstantPopup);
    aboutButton->setProperty("headerAction", true);
    aboutButton->setCursor(Qt::PointingHandCursor);
    actionsLayout->addWidget(aboutButton);

    headerLayout->addLayout(actionsLayout);
    ui->verticalLayout_3->insertWidget(0, header);
    ui->verticalLayout_3->setContentsMargins(16, 16, 16, 16);
    ui->verticalLayout_3->setSpacing(12);
    updateThemeButton();
}

void MainWindow::setupSectionCards()
{
    QWidget* uploadsCard = ui->layoutWidget;
    QWidget* downloadsCard = ui->layoutWidget_2;

    uploadsCard->setProperty("card", true);
    uploadsCard->setAttribute(Qt::WA_StyledBackground, true);
    downloadsCard->setProperty("card", true);
    downloadsCard->setAttribute(Qt::WA_StyledBackground, true);

    ui->verticalLayout->setContentsMargins(12, 12, 12, 12);
    ui->verticalLayout->setSpacing(10);
    ui->verticalLayout_2->setContentsMargins(12, 12, 12, 12);
    ui->verticalLayout_2->setSpacing(10);
    ui->splitter->setHandleWidth(10);

    mUploadsCount = new QLabel(uploadsCard);
    mUploadsCount->setProperty("sectionCount", true);
    mUploadsCount->setAlignment(Qt::AlignCenter);
    ui->horizontalLayout->insertWidget(2, mUploadsCount);

    mDownloadsCount = new QLabel(downloadsCard);
    mDownloadsCount->setProperty("sectionCount", true);
    mDownloadsCount->setAlignment(Qt::AlignCenter);
    ui->horizontalLayout_2->insertWidget(2, mDownloadsCount);

    mUploadsEmpty = new QLabel(uploadsCard);
    mUploadsEmpty->setProperty("emptyState", true);
    mUploadsEmpty->setText(tr("No uploads yet.\nUse Send files or Send folder to get started."));
    mUploadsEmpty->setAlignment(Qt::AlignCenter);
    mUploadsEmpty->setWordWrap(true);
    mUploadsEmpty->setMinimumHeight(72);
    mUploadsEmpty->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    ui->verticalLayout->insertWidget(1, mUploadsEmpty);

    mDownloadsEmpty = new QLabel(downloadsCard);
    mDownloadsEmpty->setProperty("emptyState", true);
    mDownloadsEmpty->setText(tr("No downloads yet.\nIncoming files will appear here."));
    mDownloadsEmpty->setAlignment(Qt::AlignCenter);
    mDownloadsEmpty->setWordWrap(true);
    mDownloadsEmpty->setMinimumHeight(72);
    mDownloadsEmpty->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    ui->verticalLayout_2->insertWidget(1, mDownloadsEmpty);

    auto watchModel = [this](TransferTableModel* model) {
        connect(model, &QAbstractItemModel::rowsInserted, this,
                [this](const QModelIndex&, int, int) { updateSectionCounts(); });
        connect(model, &QAbstractItemModel::rowsRemoved, this,
                [this](const QModelIndex&, int, int) { updateSectionCounts(); });
        connect(model, &QAbstractItemModel::modelReset, this,
                [this]() { updateSectionCounts(); });
        connect(model, &QAbstractItemModel::dataChanged, this,
                [this](const QModelIndex& topLeft, const QModelIndex& bottomRight, const QVector<int>&) {
                    const int stateColumn = (int) TransferTableModel::Column::State;
                    if (topLeft.column() <= stateColumn && bottomRight.column() >= stateColumn)
                        updateSectionCounts();
                });
    };
    watchModel(mSenderModel);
    watchModel(mReceiverModel);
    updateSectionCounts();
}

void MainWindow::updateSectionCounts()
{
    if (!mUploadsCount || !mDownloadsCount || !mUploadsEmpty || !mDownloadsEmpty)
        return;

    auto activeCount = [](TransferTableModel* model) {
        int count = 0;
        for (int row = 0; row < model->rowCount(); ++row) {
            TransferInfo* info = model->getTransferInfo(row);
            if (!info)
                continue;
            const TransferState state = info->getState();
            if (state == TransferState::Waiting || state == TransferState::Transfering ||
                state == TransferState::Paused)
                ++count;
        }
        return count;
    };

    const int senderTotal = mSenderModel->rowCount();
    const int receiverTotal = mReceiverModel->rowCount();
    mUploadsCount->setText(tr("%1 active / %2 total").arg(activeCount(mSenderModel)).arg(senderTotal));
    mDownloadsCount->setText(tr("%1 active / %2 total").arg(activeCount(mReceiverModel)).arg(receiverTotal));

    mUploadsEmpty->setVisible(senderTotal == 0);
    mDownloadsEmpty->setVisible(receiverTotal == 0);
    ui->senderTableView->setVisible(senderTotal > 0);
    ui->receiverTableView->setVisible(receiverTotal > 0);
}

void MainWindow::updateThemeButton()
{
    if (!mThemeButton)
        return;
    mThemeButton->setText(mDarkMode ? tr("Light") : tr("Dark"));
    mThemeButton->setToolTip(mDarkMode ? tr("Switch to light theme") : tr("Switch to dark theme"));
    mThemeButton->setAccessibleName(mThemeButton->toolTip());
}

void MainWindow::toggleTheme()
{
    mDarkMode = !mDarkMode;
    qApp->setStyleSheet(Theme::styleSheet(mDarkMode));
    updateThemeButton();
}

void MainWindow::setupActions()
{
    mShowMainWindowAction = new QAction(tr("Show Main Window"), this);
    connect(mShowMainWindowAction, &QAction::triggered, this, &MainWindow::onShowMainWindowTriggered);
    mSendFilesAction = new QAction(QIcon(":/img/file.png"), tr("Send files..."), this);
    connect(mSendFilesAction, &QAction::triggered, this, &MainWindow::onSendFilesActionTriggered);
    mSendFolderAction = new QAction(QIcon(":/img/folder.png"), tr("Send folders..."), this);
    connect(mSendFolderAction, &QAction::triggered, this, &MainWindow::onSendFolderActionTriggered);
    mSettingsAction = new QAction(QIcon(":/img/settings.png"), tr("Settings"), this);
    connect(mSettingsAction, &QAction::triggered, this, &MainWindow::onSettingsActionTriggered);
    mAboutAction = new QAction(QIcon(":/img/about.png"), tr("About"), this);
    mAboutAction->setMenuRole(QAction::AboutRole);
    connect(mAboutAction, &QAction::triggered, this, &MainWindow::onAboutActionTriggered);
    mAboutQtAction = new QAction(tr("About Qt"), this);
    mAboutQtAction->setMenuRole(QAction::AboutQtRole);
    connect(mAboutQtAction, &QAction::triggered, QApplication::instance(), &QApplication::aboutQt);
    mQuitAction = new QAction(tr("Quit"), this);
    connect(mQuitAction, &QAction::triggered, this, &MainWindow::quitApp);

    mSenderOpenAction = new QAction(tr("Open"), this);
    connect(mSenderOpenAction, &QAction::triggered, this, &MainWindow::openSenderFileInCurrentIndex);
    mSenderOpenFolderAction = new QAction(tr("Open folder"), this);
    connect(mSenderOpenFolderAction, &QAction::triggered, this, &MainWindow::openSenderFolderInCurrentIndex);
    mSenderRemoveAction = new QAction(QIcon(":/img/remove.png"), tr("Remove"), this);
    connect(mSenderRemoveAction, &QAction::triggered, this, &MainWindow::removeSenderItemInCurrentIndex);
    mSenderClearAction = new QAction(QIcon(":/img/clear.png"), tr("Clear"), this);
    connect(mSenderClearAction, &QAction::triggered, this, &MainWindow::onSenderClearClicked);
    mSenderPauseAction = new QAction(QIcon(":/img/pause.png"), tr("Pause"), this);
    connect(mSenderPauseAction, &QAction::triggered, this, &MainWindow::onSenderPauseClicked);
    mSenderResumeAction = new QAction(QIcon(":/img/resume.png"), tr("Resume"), this);
    connect(mSenderResumeAction, &QAction::triggered, this, &MainWindow::onSenderResumeClicked);
    mSenderCancelAction = new QAction(QIcon(":/img/cancel.png"), tr("Cancel"), this);
    connect(mSenderCancelAction, &QAction::triggered, this, &MainWindow::onSenderCancelClicked);

    mRecOpenAction = new QAction(tr("Open"), this);
    connect(mRecOpenAction, &QAction::triggered, this, &MainWindow::openReceiverFileInCurrentIndex);
    mRecOpenFolderAction = new QAction(tr("Open folder"), this);
    connect(mRecOpenFolderAction, &QAction::triggered, this, &MainWindow::openReceiverFolderInCurrentIndex);
    mRecRemoveAction = new QAction(QIcon(":/img/remove.png"), tr("Remove"), this);
    connect(mRecRemoveAction, &QAction::triggered, this, &MainWindow::removeReceiverItemInCurrentIndex);
    mRecDeleteAction = new QAction(tr("Delete from disk"), this);
    connect(mRecDeleteAction, &QAction::triggered, this, &MainWindow::deleteReceiverFileInCurrentIndex);
    mRecClearAction = new QAction(QIcon(":/img/clear.png"), tr("Clear"), this);
    connect(mRecClearAction, &QAction::triggered, this, &MainWindow::onReceiverClearClicked);
    mRecPauseAction = new QAction(QIcon(":/img/pause.png"), tr("Pause"), this);
    connect(mRecPauseAction, &QAction::triggered, this, &MainWindow::onReceiverPauseClicked);
    mRecResumeAction = new QAction(QIcon(":/img/resume.png"), tr("Resume"), this);
    connect(mRecResumeAction, &QAction::triggered, this, &MainWindow::onReceiverResumeClicked);
    mRecCancelAction = new QAction(QIcon(":/img/cancel.png"), tr("Cancel"), this);
    connect(mRecCancelAction, &QAction::triggered, this, &MainWindow::onReceiverCancelClicked);
}

void MainWindow::setupSystrayIcon()
{
    if (!QSystemTrayIcon::isSystemTrayAvailable()) {
        mSystrayIcon = nullptr;
        return;
    }

    mSystrayMenu = new QMenu(this);
    mSystrayMenu->addAction(mShowMainWindowAction);
    mSystrayMenu->addSeparator();
    mSystrayMenu->addAction(mSendFilesAction);
    mSystrayMenu->addAction(mSendFolderAction);
    mSystrayMenu->addSeparator();
    mSystrayMenu->addAction(mAboutAction);
    mSystrayMenu->addAction(mAboutQtAction);
    mSystrayMenu->addSeparator();
    mSystrayMenu->addAction(mQuitAction);

    mSystrayIcon = new QSystemTrayIcon(QIcon(":/img/systray-icon.png"), this);
    mSystrayIcon->setToolTip(PROGRAM_NAME);
    mSystrayIcon->setContextMenu(mSystrayMenu);
    mSystrayIcon->show();
}
