#include <QtDebug>
#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QStandardPaths>
#include <QDesktopServices>
#include <QUrl>
#include <QMainWindow>
#include <QMessageBox>
#include <QFileDialog>
#include <QActionGroup>
#include <QApplication>

#include "QsLog.h"
#include "mainwindow.h"
#include "ui_mainwindow.h"
#include "eutils.h"

MainWindow *mainWin;

MainWindow::MainWindow(QWidget *parent, ModbusAdapter *adapter, ModbusCommSettings *settings) :
    QMainWindow(parent), m_modbus(adapter), m_modbusCommSettings(settings),
    ui(new Ui::MainWindow)
{
    //setup UI
    ui->setupUi(this);
    ui->sbNoOfRegs->setEnabled(true);
    ui->actionRead_Write->setEnabled(false);
    ui->actionScan->setEnabled(false);
    ui->sbStartAddress->setMinimum(m_modbusCommSettings->baseAddr().toInt());
    ui->cmbFrmt->setCurrentIndex(m_modbusCommSettings->frmt());
    ui->cmbFunctionCode->setCurrentIndex(m_modbusCommSettings->functionCode());
    ui->cmbModbusMode->setCurrentIndex(m_modbusCommSettings->modbusMode());
    ui->sbSlaveID->setValue(m_modbusCommSettings->slaveID());
    ui->spInterval->setValue(m_modbusCommSettings->scanRate());
    ui->sbStartAddress->setValue(m_modbusCommSettings->startAddr());
    ui->sbNoOfRegs->setValue(m_modbusCommSettings->noOfRegs());
    ui->chkSigned->setVisible(false);
    ui->tblRegisters->setStyleSheet("QHeaderView::section { background-color:lightGray }");

    //UI - dialogs
    m_dlgAbout = new About();
    connect(ui->actionAbout,SIGNAL(triggered()),m_dlgAbout,SLOT(show()));
    m_dlgModbusRTU = new SettingsModbusRTU(this,m_modbusCommSettings);
    connect(ui->actionSerial_RTU,SIGNAL(triggered()),this,SLOT(showSettingsModbusRTU()));
    m_dlgModbusTCP = new SettingsModbusTCP(this,m_modbusCommSettings);
    connect(ui->actionTCP,SIGNAL(triggered()),this,SLOT(showSettingsModbusTCP()));
    m_dlgSettings = new Settings(this,m_modbusCommSettings);
    connect(ui->actionSettings,SIGNAL(triggered()),this,SLOT(showSettings()));
    m_busMonitor = new BusMonitor(this, m_modbus->rawModel);
    connect(ui->actionBus_Monitor,SIGNAL(triggered()),this,SLOT(showBusMonitor()));
    m_tools = new Tools(this, m_modbus, m_modbusCommSettings);
    connect(ui->actionTools,SIGNAL(triggered()),this,SLOT(showTools()));

    //UI - connections
    connect(ui->cmbModbusMode,SIGNAL(currentIndexChanged(int)),this,SLOT(changedModbusMode(int)));
    connect(ui->cmbFunctionCode,SIGNAL(currentIndexChanged(int)),this,SLOT(changedFunctionCode(int)));
    connect(ui->cmbFrmt,SIGNAL(currentIndexChanged(int)),this,SLOT(changedFrmt(int)));
    connect(ui->chkSigned,SIGNAL(toggled(bool)),this,SLOT(changedDecSign(bool)));
    connect(ui->cmbStartAddrBase,SIGNAL(currentIndexChanged(int)),this,SLOT(changedStartAddrBase(int)));
    connect(ui->sbSlaveID,SIGNAL(valueChanged(int)),this,SLOT(changedSlaveID(int)));
    connect(ui->sbNoOfRegs,SIGNAL(valueChanged(int)),this,SLOT(changedNoOfRegs(int)));
    connect(ui->sbStartAddress,SIGNAL(valueChanged(int)),this,SLOT(changedStartAddress(int)));
    connect(ui->spInterval,SIGNAL(valueChanged(int)),this,SLOT(changedScanRate(int)));
    connect(ui->sbPrecision,SIGNAL(valueChanged(int)),this,SLOT(changedFloatPrecision(int)));
    connect(ui->actionClear,SIGNAL(triggered()),this,SLOT(clearItems()));
    connect(ui->actionRead_Write,SIGNAL(triggered()),this,SLOT(modbusRequest()));
    connect(ui->actionScan,SIGNAL(toggled(bool)),this,SLOT(modbusScanCycle(bool)));
    connect(ui->actionConnect,SIGNAL(toggled(bool)),this,SLOT(changedConnect(bool)));
    connect(ui->actionReset_Counters,SIGNAL(triggered()),this,SIGNAL(resetCounters()));
    connect(ui->actionOpenLogFile,SIGNAL(triggered()),this,SLOT(openLogFile()));
    connect(ui->actionHeaders,SIGNAL(triggered(bool)),this,SLOT(showHeaders(bool)));
    connect(ui->actionModbus_Manual,SIGNAL(triggered()),this,SLOT(openModbusManual()));
    connect(ui->actionLoad_Session,SIGNAL(triggered(bool)),this,SLOT(loadSession()));
    connect(ui->actionSave_Session,SIGNAL(triggered(bool)),this,SLOT(saveSession()));
    connect(m_dlgSettings, SIGNAL(changedEndianess(int)),this,SLOT(changedEndianess(int)));

    //Adapter and delegate error/busy feedback without global GUI coupling
    connect(m_modbus, &ModbusAdapter::errorOccurred, this, [this](const QString &message) {
        showUpInfoBar(message, InfoBar::Error);
    });
    connect(m_modbus, &ModbusAdapter::errorCleared, this, [this]() {
        hideInfoBar();
    });
    connect(m_modbus, &ModbusAdapter::transactionBusyChanged, this, [](bool busy) {
        if (busy)
            QApplication::setOverrideCursor(Qt::WaitCursor);
        else
            QApplication::restoreOverrideCursor();
    });
    connect(m_modbus->regModel->itemDelegate(), &RegistersDataDelegate::validationError,
            this, [this](const QString &message) {
        showUpInfoBar(message, InfoBar::Error);
    });
    connect(m_modbus->regModel->itemDelegate(), &RegistersDataDelegate::validationCleared,
            this, [this]() {
        hideInfoBar();
    });

    //UI - status
    m_statusInd = new QLabel;
    m_statusInd->setFixedSize( 16, 16 );
    m_statusText = new QLabel;
    m_baseAddr = new QLabel(tr("Base Addr : ") + "0");
    m_statusPackets = new QLabel(tr("Packets : ") + "0");
    m_statusPackets->setStyleSheet("QLabel {color:blue;}");
    m_statusErrors = new QLabel(tr("Errors : ") + "0");
    m_statusErrors->setStyleSheet("QLabel {color:red;}");
    m_endian = new QLabel(tr("Endian : ") + EUtils::endianness(m_modbusCommSettings->endian()));
    m_endian->setStyleSheet("QLabel {color:black;}");
    ui->statusBar->addWidget(m_statusInd);
    ui->statusBar->addWidget(m_statusText, 10);
    ui->statusBar->addWidget(m_baseAddr, 10);
    ui->statusBar->addWidget(m_statusPackets, 10);
    ui->statusBar->addWidget(m_endian, 10);
    ui->statusBar->addWidget(m_statusErrors, 10);
    m_statusInd->setPixmap(QPixmap(":/img/ballorange-16.png"));

    //Setup Toolbar
    ui->mainToolBar->addAction(ui->actionLoad_Session);
    ui->mainToolBar->addAction(ui->actionSave_Session);
    ui->mainToolBar->addAction(ui->actionConnect);
    ui->mainToolBar->addAction(ui->actionRead_Write);
    ui->mainToolBar->addAction(ui->actionScan);
    ui->mainToolBar->addAction(ui->actionClear);
    ui->mainToolBar->addAction(ui->actionReset_Counters);
    ui->mainToolBar->addSeparator();
    ui->mainToolBar->addAction(ui->actionOpenLogFile);
    ui->mainToolBar->addAction(ui->actionBus_Monitor);
    ui->mainToolBar->addAction(ui->actionTools);
    ui->mainToolBar->addAction(ui->actionHeaders);
    ui->mainToolBar->addSeparator();
    ui->mainToolBar->addAction(ui->actionSerial_RTU);
    ui->mainToolBar->addAction(ui->actionTCP);
    ui->mainToolBar->addAction(ui->actionSettings);
    ui->mainToolBar->addSeparator();
    ui->mainToolBar->addAction(ui->actionModbus_Manual);
    ui->mainToolBar->addAction(ui->actionAbout);
    ui->mainToolBar->addAction(ui->actionExit);

    //Init models
    ui->tblRegisters->setItemDelegate(m_modbus->regModel->itemDelegate());
    ui->tblRegisters->setModel(m_modbus->regModel->model);
    ui->tblRegisters->horizontalHeader()->hide();
    ui->tblRegisters->verticalHeader()->hide();
    changedFrmt(m_modbusCommSettings->frmt());
    m_modbus->regModel->setStartAddrBase(10);
    m_modbus->regModel->setEndian(m_modbusCommSettings->endian());
    m_modbus->setBaseAddr(m_modbusCommSettings->baseAddr().toInt());
    m_modbus->regModel->setFloatPrecision(m_modbusCommSettings->floatPrecision());
    m_modbus->setReadOutputsBeforeWrite(m_modbusCommSettings->readOutputsBeforeWrite());
    clearItems();//init model ui

    //Update UI
    changedFunctionCode(m_modbusCommSettings->functionCode());
    changedModbusMode(m_modbusCommSettings->modbusMode());
    updateStatusBar();
    refreshView();

    //Logging level
    QActionGroup *logLevelGroup = new QActionGroup(this);
    logLevelGroup->setExclusive(true);
    QList<QAction *> logLevelActions;
    logLevelActions << ui->actionLogDisable << ui->actionLogFatal << ui->actionLogError
                    << ui->actionLogWarning << ui->actionLogInfo << ui->actionLogDebug
                    << ui->actionLogTrace;
    const QsLogging::Level logLevels[] = {QsLogging::OffLevel, QsLogging::FatalLevel, QsLogging::ErrorLevel,
                                          QsLogging::WarnLevel, QsLogging::InfoLevel, QsLogging::DebugLevel,
                                          QsLogging::TraceLevel};
    int currentLoggingLevel = m_modbusCommSettings->loggingLevel();
    const int requestedLoggingLevel = currentLoggingLevel;
    const bool loggingLevelOutOfRange = currentLoggingLevel < 0 || currentLoggingLevel > 6;
    if (loggingLevelOutOfRange)
        currentLoggingLevel = QsLogging::InfoLevel;
    for (int i = 0; i < logLevelActions.size(); ++i) {
        logLevelActions[i]->setData(logLevels[i]);
        logLevelGroup->addAction(logLevelActions[i]);
        logLevelActions[i]->setChecked(logLevels[i] == currentLoggingLevel);
    }
    connect(logLevelGroup,SIGNAL(triggered(QAction*)),this,SLOT(changedLoggingLevel(QAction*)));
    QsLogging::Logger::instance().setLoggingLevel((QsLogging::Level)currentLoggingLevel);
    if (loggingLevelOutOfRange) {
        QLOG_WARN() << "invalid_config_logging_level configured_value=" << requestedLoggingLevel
                    << "applied=Info";
    }
    QLOG_DEBUG() << "main_window_ready logging_level=" << currentLoggingLevel;

}

MainWindow::~MainWindow()
{

    if (m_modbus)
        m_modbus->modbusDisConnect();
    delete ui;

    QLOG_INFO() << "app_stop packets=" << (m_modbus ? m_modbus->packets() : -1)
                << "errors=" << (m_modbus ? m_modbus->errors() : -1);

}

void MainWindow::showSettingsModbusRTU()
{

    //Show RTU Settings Dialog
    m_dlgModbusRTU->modbus_connected = m_modbus->isConnected();
    if (m_dlgModbusRTU->exec()==QDialog::Accepted) {
        QLOG_DEBUG() << "settings_accepted dialog=rtu serial=" << m_modbusCommSettings->serialPortName()
                     << "baud=" << m_modbusCommSettings->baud()
                     << "parity=" << m_modbusCommSettings->parity()
                     << "data_bits=" << m_modbusCommSettings->dataBits()
                     << "stop_bits=" << m_modbusCommSettings->stopBits();
        updateStatusBar();
        m_modbusCommSettings->saveSettings();
    }
    else
        QLOG_DEBUG() << "settings_rejected dialog=rtu";

}

void MainWindow::showSettingsModbusTCP()
{

    //Show TCP Settings Dialog
    m_dlgModbusTCP->modbus_connected = m_modbus->isConnected();
    if (m_dlgModbusTCP->exec()==QDialog::Accepted) {
        QLOG_DEBUG() << "settings_accepted dialog=tcp ip=" << m_modbusCommSettings->slaveIP()
                     << "port=" << m_modbusCommSettings->TCPPort();
        updateStatusBar();
        m_modbusCommSettings->saveSettings();
    }
    else
        QLOG_DEBUG() << "settings_rejected dialog=tcp";

}

void MainWindow::showSettings()
{

    //Show General Settings Dialog
    m_dlgSettings->modbus_connected = m_modbus->isConnected();
    if (m_dlgSettings->exec()==QDialog::Accepted) {
        QLOG_DEBUG() << "settings_accepted dialog=general timeout_s=" << m_modbusCommSettings->timeOut()
                     << "max_no_lines=" << m_modbusCommSettings->maxNoOfLines()
                     << "base_addr=" << m_modbusCommSettings->baseAddr()
                     << "endian=" << m_modbusCommSettings->endian();
        m_modbus->rawModel->setMaxNoOfLines(m_modbusCommSettings->maxNoOfLines().toInt());
        m_modbus->setTimeOut(m_modbusCommSettings->timeOut().toInt());
        ui->sbStartAddress->setMinimum(m_modbusCommSettings->baseAddr().toInt());
        m_modbus->setBaseAddr(m_modbusCommSettings->baseAddr().toInt());
        m_modbus->regModel->setEndian(m_modbusCommSettings->endian());
        m_modbusCommSettings->saveSettings();
    }
    else
        QLOG_DEBUG() << "settings_rejected dialog=general";

    updateStatusBar();

}

void MainWindow::showBusMonitor()
{

    //Show Bus Monitor

    m_modbus->rawModel->setMaxNoOfLines(m_modbusCommSettings->maxNoOfLines().toInt());
    m_busMonitor->move(this->x() + this->width() + 20, this->y());
    m_busMonitor->show();

}

void MainWindow::showTools()
{

    //Show Tools

    m_tools->move(this->x() + this->width() + 40, this->y() + 20);
    m_tools->show();

}

void MainWindow::changedModbusMode(int currIndex)
{

    //Change lblSlave text : Slave Addr, Unit ID

    QLOG_TRACE()<<  "Modbus Mode changed. Index = " << currIndex;
    m_modbusCommSettings->setModbusMode(currIndex);
    m_modbusCommSettings->saveSettings();

    if (currIndex == 0) { //RTU
        ui->lblSlave->setText("Slave Addr");
    }
    else { //TCP
       ui->lblSlave->setText("Unit ID");
    }

    updateStatusBar();

}

void MainWindow::changedFunctionCode(int currIndex)
{

    //Enable-Disable number of coils or registers

    QLOG_TRACE()<<  "Function Code changed. Index = " << currIndex;
    m_modbusCommSettings->setFunctionCode(currIndex);
    m_modbusCommSettings->saveSettings();

    const int functionCode = EUtils::ModbusFunctionCode(currIndex);
    QString String_number_of_coils(tr("Number of Coils"));
    QString String_number_of_inputs(tr("Number of Inputs"));
    QString String_number_of_registers(tr("Number of Registers"));
    switch(functionCode)//Label = Read Request, Write Request
    {
        case MODBUS_FC_READ_COILS:
                m_modbus->regModel->setIs16Bit(false);
                ui->sbNoOfRegs->setEnabled(true);
                ui->sbNoOfRegs->setMaximum(MODBUS_MAX_READ_BITS);
                ui->lblNoOfCoils->setText(String_number_of_coils);
                ui->cmbFrmt->setCurrentIndex(0);
                ui->cmbFrmt->setEnabled(false);
                break;
        case MODBUS_FC_READ_DISCRETE_INPUTS:
                m_modbus->regModel->setIs16Bit(false);
                ui->sbNoOfRegs->setEnabled(true);
                ui->sbNoOfRegs->setMaximum(MODBUS_MAX_READ_BITS);
                ui->lblNoOfCoils->setText(String_number_of_inputs);
                ui->cmbFrmt->setCurrentIndex(0);
                ui->cmbFrmt->setEnabled(false);
                break;
        case MODBUS_FC_READ_HOLDING_REGISTERS:
                m_modbus->regModel->setIs16Bit(true);
                ui->sbNoOfRegs->setEnabled(true);
                ui->sbNoOfRegs->setMaximum(MODBUS_MAX_READ_REGISTERS);
                ui->lblNoOfCoils->setText(String_number_of_registers);
                ui->cmbFrmt->setEnabled(true);
                break;
        case MODBUS_FC_READ_INPUT_REGISTERS:
                m_modbus->regModel->setIs16Bit(true);
                ui->sbNoOfRegs->setEnabled(true);
                ui->sbNoOfRegs->setMaximum(MODBUS_MAX_READ_REGISTERS);
                ui->lblNoOfCoils->setText(String_number_of_registers);
                ui->cmbFrmt->setEnabled(true);
                break;
        case MODBUS_FC_WRITE_SINGLE_COIL:
                m_modbus->regModel->setIs16Bit(false);
                ui->sbNoOfRegs->setMaximum(1);
                ui->sbNoOfRegs->setValue(1);
                ui->sbNoOfRegs->setEnabled(false);
                ui->lblNoOfCoils->setText(String_number_of_coils);
                ui->cmbFrmt->setCurrentIndex(0);
                ui->cmbFrmt->setEnabled(false);
                break;
        case MODBUS_FC_WRITE_MULTIPLE_COILS:
                m_modbus->regModel->setIs16Bit(false);
                ui->sbNoOfRegs->setMaximum(MODBUS_MAX_WRITE_BITS);
                if (ui->sbNoOfRegs->value() < 2)
                    ui->sbNoOfRegs->setValue(2);
                ui->sbNoOfRegs->setEnabled(true);
                ui->lblNoOfCoils->setText(String_number_of_coils);
                ui->cmbFrmt->setCurrentIndex(0);
                ui->cmbFrmt->setEnabled(false);
                break;
        case MODBUS_FC_WRITE_SINGLE_REGISTER:
                m_modbus->regModel->setIs16Bit(true);
                ui->sbNoOfRegs->setMaximum(1);
                ui->sbNoOfRegs->setValue(1);
                ui->sbNoOfRegs->setEnabled(false);
                ui->lblNoOfCoils->setText(String_number_of_registers);
                ui->cmbFrmt->setEnabled(true);
                break;
        case MODBUS_FC_WRITE_MULTIPLE_REGISTERS:
                m_modbus->regModel->setIs16Bit(true);
                ui->sbNoOfRegs->setMaximum(MODBUS_MAX_WRITE_REGISTERS);
                if (ui->sbNoOfRegs->value() < 2)
                    ui->sbNoOfRegs->setValue(2);
                ui->sbNoOfRegs->setEnabled(true);
                ui->lblNoOfCoils->setText(String_number_of_registers);
                ui->cmbFrmt->setEnabled(true);
                break;
        default:
                m_modbus->regModel->setIs16Bit(false);
                ui->sbNoOfRegs->setMaximum(MODBUS_MAX_READ_BITS);
                ui->sbNoOfRegs->setValue(1);
                ui->sbNoOfRegs->setEnabled(true);
                ui->lblNoOfCoils->setText(String_number_of_coils);
                ui->cmbFrmt->setEnabled(true);
                break;
     }

    m_modbus->setNumOfRegs(ui->sbNoOfRegs->value());
    addItems();

}

void MainWindow::changedFrmt(int currIndex)
{

    //Change Format

    QLOG_TRACE()<<  "Format changed. Index = " << currIndex;
    m_modbusCommSettings->setFrmt(currIndex);
    m_modbusCommSettings->saveSettings();

    switch(currIndex)
    {
        case 0:
                ui->chkSigned->setVisible(false);
                ui->chkSigned->setChecked(false);
                m_modbus->regModel->setFrmt(EUtils::Bin);
                ui->lblPrecision->setVisible(false);
                ui->sbPrecision->setVisible(false);
                ui->sbNoOfRegs->setMinimum(1);
                break;
        case 1:
                ui->chkSigned->setVisible(true);
                m_modbus->regModel->setFrmt(EUtils::Dec);
                ui->lblPrecision->setVisible(false);
                ui->sbPrecision->setVisible(false);
                ui->sbNoOfRegs->setMinimum(1);
                break;
        case 2:
                ui->chkSigned->setVisible(false);
                ui->chkSigned->setChecked(false);
                m_modbus->regModel->setFrmt(EUtils::Hex);
                ui->lblPrecision->setVisible(false);
                ui->sbPrecision->setVisible(false);
                 ui->sbNoOfRegs->setMinimum(1);
                break;
        case 3:
                ui->chkSigned->setVisible(false);
                ui->chkSigned->setChecked(false);
                m_modbus->regModel->setFrmt(EUtils::Float);
                ui->lblPrecision->setVisible(true);
                ui->sbPrecision->setVisible(true);
                ui->sbNoOfRegs->setMinimum(1);
                break;
        default:
                m_modbus->regModel->setFrmt(EUtils::Dec);
                ui->chkSigned->setVisible(true);
                ui->lblPrecision->setVisible(false);
                ui->sbPrecision->setVisible(false);
                ui->sbNoOfRegs->setMinimum(1);
                break;
     }

    //clear table on format change
    addItems();

}

void MainWindow::changedDecSign(bool value)
{
    //Change Dec Signed - Unsigned

    QLOG_TRACE()<<  "Dec Signed-Unsigned changed. Signed = " << value;

    m_modbus->regModel->setIsSigned(value);

}

void MainWindow::changedScanRate(int value)
{

    //Enable-Disable Time Interval

    QLOG_TRACE()<<  "ScanRate changed. Value = " << value;
    m_modbusCommSettings->setScanRate(value);
    m_modbusCommSettings->saveSettings();

    m_modbus->setScanRate(value);

}

void MainWindow::changedConnect(bool value)
{

    //Connect - Disconnect

    if (value) { //Connected
        modbusConnect(true);
        // Outcome is logged by ModbusAdapter (connected/connect_failed);
        // do not assert success here.
    }
    else { //Disconnected
        modbusConnect(false);
    }

    m_modbus->resetCounters();
    refreshView();

}

void MainWindow::changedSlaveID(int value)
{

    //Slave ID

    QLOG_TRACE()<<  "Slave ID Changed. Value = " << value;
    m_modbusCommSettings->setSlaveID(value);
    m_modbusCommSettings->saveSettings();

}

void MainWindow::changedEndianess(int endian)
{

    //Endianess

    QLOG_TRACE() << "endianness_changed value=" << endian;

    //clear table on endianess change
    addItems();

}

void MainWindow::changedLoggingLevel(QAction *action)
{

    //Logging level
    const int loggingLevel = action->data().toInt();
    const int previousLevel = static_cast<int>(QsLogging::Logger::instance().loggingLevel());
    static const char *levelNames[] = {"Trace", "Debug", "Info", "Warn", "Error", "Fatal", "Off"};
    const QString previousName = (previousLevel >= 0 && previousLevel <= 6) ? levelNames[previousLevel] : QStringLiteral("Unknown");
    const QString newName = (loggingLevel >= 0 && loggingLevel <= 6) ? levelNames[loggingLevel] : QStringLiteral("Unknown");

    if (QActionGroup *group = action->actionGroup()) {
        foreach (QAction *groupAction, group->actions())
            groupAction->setChecked(groupAction == action);
    }
    m_modbusCommSettings->setLoggingLevel(loggingLevel);
    QsLogging::Logger::instance().setLoggingLevel((QsLogging::Level)loggingLevel);
    m_modbusCommSettings->saveSettings();

    // Confirm at a level the new setting will actually emit. For Off the
    // change is intentionally only visible in the previous level's log.
    switch (loggingLevel) {
    case QsLogging::TraceLevel:
    case QsLogging::DebugLevel:
    case QsLogging::InfoLevel:
        QLOG_INFO() << "logging_level_changed from=" << previousName << '(' << previousLevel << ')'
                    << "to=" << newName << '(' << loggingLevel << ')';
        break;
    case QsLogging::WarnLevel:
        QLOG_WARN() << "logging_level_changed from=" << previousName << '(' << previousLevel << ')'
                    << "to=" << newName << '(' << loggingLevel << ')';
        break;
    case QsLogging::ErrorLevel:
        QLOG_ERROR() << "logging_level_changed from=" << previousName << '(' << previousLevel << ')'
                     << "to=" << newName << '(' << loggingLevel << ')';
        break;
    case QsLogging::FatalLevel:
        QLOG_FATAL() << "logging_level_changed from=" << previousName << '(' << previousLevel << ')'
                     << "to=" << newName << '(' << loggingLevel << ')';
        break;
    default:
        break;
    }

}

void MainWindow::openLogFile()
{

    //Open log file
    const QString appDirPath = QCoreApplication::applicationDirPath();
    QString logPath;
    if (QFileInfo(appDirPath).isWritable()) {
        logPath = QDir(appDirPath).filePath(QStringLiteral("QModMaster.log"));
    } else {
        const QString writableDir = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
        QDir().mkpath(writableDir);
        logPath = QDir(writableDir).filePath(QStringLiteral("QModMaster.log"));
    }
    QLOG_DEBUG() << "open_log_file path=" << logPath;
    if (!QDesktopServices::openUrl(QUrl::fromLocalFile(logPath)))
        QLOG_WARN() << "open_failed kind=log_file path=" << logPath;


}

void MainWindow::openModbusManual()
{

    //Open Modbus Manual
    const QString manualPath = QDir(QCoreApplication::applicationDirPath()).filePath(QStringLiteral("ManModbus/index.html"));
    QLOG_DEBUG() << "open_modbus_manual path=" << manualPath;
    if (!QDesktopServices::openUrl(QUrl::fromLocalFile(manualPath)))
        QLOG_WARN() << "open_failed kind=modbus_manual path=" << manualPath;


}

void MainWindow::changedStartAddrBase(int currIndex)
{

    //Change Base

    QLOG_TRACE()<<  "Start Addr Base changed. Index = " << currIndex;

    switch(currIndex)
    {
        case 0:
                ui->sbStartAddress->setDisplayIntegerBase(10);
                m_modbus->regModel->setStartAddrBase(10);
                break;
        case 1:
                ui->sbStartAddress->setDisplayIntegerBase(16);
                m_modbus->regModel->setStartAddrBase(16);
                break;
        default:
                ui->sbStartAddress->setDisplayIntegerBase(10);
                m_modbus->regModel->setStartAddrBase(10);
                break;
     }

}

void MainWindow::changedStartAddress(int value)
{

    //Start Address changed
    QLOG_TRACE()<<  "Start Address changed. Value = " << value;
    m_modbusCommSettings->setStartAddr(value);
    m_modbusCommSettings->saveSettings();

    m_modbus->setStartAddr(value);
    addItems();

}

void MainWindow::changedNoOfRegs(int value)
{

    //No of regs changed
    QLOG_TRACE()<<  "No Of Regs changed. Value = " << value;
    m_modbusCommSettings->setNoOfRegs(value);
    m_modbusCommSettings->saveSettings();

    m_modbus->setNumOfRegs(value);
    addItems();

}

void MainWindow::changedFloatPrecision(int precision)
{

    //Float precision changed
    QLOG_TRACE() << "float_precision_changed value=" << precision;
    m_modbusCommSettings->setfloatPrecision(precision);
    m_modbusCommSettings->saveSettings();
    m_modbus->regModel->setFloatPrecision(precision);

}
void MainWindow::updateStatusBar()
{

    //Update status bar

    QString msg;

    if(ui->cmbModbusMode->currentIndex() == 0) { //RTU
        msg = "RTU : ";
        msg += m_modbusCommSettings->serialPortName() + " | ";
        msg += m_modbusCommSettings->baud() + ",";
        msg += m_modbusCommSettings->dataBits() + ",";
        msg += m_modbusCommSettings->stopBits() + ",";
        msg += m_modbusCommSettings->parity();
    }
    else {
        msg = "TCP : ";
        msg += m_modbusCommSettings->slaveIP() + ":";
        msg += m_modbusCommSettings->TCPPort();
    }

    m_statusText->clear();
    m_statusText->setText(msg);

    //Connection is valid
    if (m_modbus->isConnected()) {
        m_statusInd->setPixmap(QPixmap(":/icons/bullet-green-16.png"));
    }
    else {
        m_statusInd->setPixmap(QPixmap(":/icons/bullet-red-16.png"));
    }

    //base Address
    m_baseAddr->setText("Base Addr : " + m_modbusCommSettings->baseAddr());

    //endianness
    m_endian->setText(("Endian : ") +  EUtils::endianness(m_modbusCommSettings->endian()));

}

void MainWindow::addItems()
{
    int baseAddr;
    //add items

    m_modbus->setSlave(ui->sbSlaveID->value());
    m_modbus->setFunctionCode(EUtils::ModbusFunctionCode(ui->cmbFunctionCode->currentIndex()));
    m_modbus->setNumOfRegs(ui->sbNoOfRegs->value());
    //get base address
    baseAddr = m_modbusCommSettings->baseAddr().toInt();
    m_modbus->setStartAddr(ui->sbStartAddress->value() - baseAddr);

    QLOG_DEBUG() << "add_items slave=" << ui->sbSlaveID->value()
                 << "function_code=0x" << QString::number(EUtils::ModbusFunctionCode(ui->cmbFunctionCode->currentIndex()),16)
                 << "start_addr=" << ui->sbStartAddress->value()
                 << "count=" << ui->sbNoOfRegs->value();

    m_modbus->addItems();

}

void MainWindow::clearItems()
{

    //Clear items from registers model

    QLOG_TRACE()<<  "clearItems" ;

    m_modbus->regModel->clear();
    addItems();

}

void MainWindow::modbusRequest()
{

     //Request items from modbus adapter and add raw data to raw data model
    int rowCount = m_modbus->regModel->model->rowCount();
    int baseAddr;

    QLOG_TRACE() << "request_transaction rows=" << rowCount
                 << "function_code=0x" << QString::number(EUtils::ModbusFunctionCode(ui->cmbFunctionCode->currentIndex()),16);

    if (rowCount == 0) {
        mainWin->showUpInfoBar(tr("Request failed\nAdd items to Registers Table."), InfoBar::Error);
        QLOG_WARN() << "request_failed source=request reason=no_items rows=" << rowCount
                    << "function_code=0x" << QString::number(EUtils::ModbusFunctionCode(ui->cmbFunctionCode->currentIndex()),16);
        return;
    }
    else if (m_modbus->regModel->getFrmt() == EUtils::Float &&
             ui->sbNoOfRegs->value() % 2 != 0) {
        mainWin->showUpInfoBar(tr("The number of registers must be even."), InfoBar::Error);
        QLOG_WARN() << "request_failed source=request reason=odd_register_count_float count=" << ui->sbNoOfRegs->value()
                    << "format=" << m_modbus->regModel->getFrmt();
        return;
    }
    else {
        mainWin->hideInfoBar();
    }

    //get base address
    baseAddr = m_modbusCommSettings->baseAddr().toInt();

    m_modbus->setSlave(ui->sbSlaveID->value());
    m_modbus->setFunctionCode(EUtils::ModbusFunctionCode(ui->cmbFunctionCode->currentIndex()));
    m_modbus->setStartAddr(ui->sbStartAddress->value() - baseAddr);
    m_modbus->setNumOfRegs(ui->sbNoOfRegs->value());

    //Modbus data
    m_modbus->modbusTransaction();

}

void MainWindow::modbusScanCycle(bool value)
{

   //Request items from modbus adapter and add raw data to raw data model
   int rowCount = m_modbus->regModel->model->rowCount();
   int baseAddr;

   if (value && rowCount == 0) {
       //mainWin->showUpInfoBar(tr("Request failed\nAdd items to Registers Table."), InfoBar::Error);
       QLOG_WARN() << "request_failed source=scan reason=no_items rows=" << rowCount
                   << "function_code=0x" << QString::number(EUtils::ModbusFunctionCode(ui->cmbFunctionCode->currentIndex()),16);
       QMessageBox::critical(this, "QModMaster", tr("Request failed\nAdd items to Registers Table."));
       ui->actionScan->setChecked(false);
       return;
   }
   else if (value && m_modbus->regModel->getFrmt() == EUtils::Float &&
            ui->sbNoOfRegs->value() % 2 != 0) {
       //mainWin->showUpInfoBar(tr("The number of registers must be even."), InfoBar::Error);
       QLOG_WARN() << "request_failed source=scan reason=odd_register_count_float count=" << ui->sbNoOfRegs->value()
                   << "format=" << m_modbus->regModel->getFrmt();
       QMessageBox::critical(this, "QModMaster", tr("The number of registers must be even."));
       ui->actionScan->setChecked(false);
       return;
   }
   else {
       mainWin->hideInfoBar();
   }

   //get base address
   baseAddr = m_modbusCommSettings->baseAddr().toInt();

   m_modbus->setSlave(ui->sbSlaveID->value());
   m_modbus->setFunctionCode(EUtils::ModbusFunctionCode(ui->cmbFunctionCode->currentIndex()));
   m_modbus->setStartAddr(ui->sbStartAddress->value() - baseAddr);
   m_modbus->setNumOfRegs(ui->sbNoOfRegs->value());

     //Start-Stop poll timer
     if (value){
         if (ui->spInterval->value() < m_modbusCommSettings->timeOut().toInt() * 1000 * 2){
             QLOG_WARN() << "scan_rejected reason=interval_below_minimum interval_ms=" << ui->spInterval->value()
                         << "timeout_s=" << m_modbusCommSettings->timeOut()
                         << "required_at_least_ms=" << m_modbusCommSettings->timeOut().toInt() * 1000 * 2;
             // Deselect scan mode; toggled(false) stops polling and restores the UI.
             ui->actionScan->setChecked(false);
             mainWin->showUpInfoBar(tr("Scan rate  should be at least 2 * Timeout."), InfoBar::Error);
             return;
         }
         else {
             m_modbus->setScanRate(ui->spInterval->value());
             m_modbus->startPollTimer();
             QLOG_INFO() << "scan_started interval_ms=" << ui->spInterval->value()
                         << "function_code=0x" << QString::number(EUtils::ModbusFunctionCode(ui->cmbFunctionCode->currentIndex()),16)
                         << "slave=" << ui->sbSlaveID->value();
         }
     }
     else {
         QLOG_INFO() << "scan_stopped packets=" << m_modbus->packets() << "errors=" << m_modbus->errors();
         m_modbus->stopPollTimer();
     }

    //Update UI
    ui->cmbFunctionCode->setEnabled(!value);
    ui->sbSlaveID->setEnabled(!value);
    ui->sbStartAddress->setEnabled(!value);
    ui->spInterval->setEnabled(!value);
    ui->cmbStartAddrBase->setEnabled(!value);
    if (!value)
        changedFunctionCode(ui->cmbFunctionCode->currentIndex());
    else
        ui->sbNoOfRegs->setEnabled(false);

}

void MainWindow::modbusConnect(bool connect)
 {

    //Modbus connect - RTU/TCP
    QLOG_DEBUG() << "connect_requested value=" << connect << "mode_index=" << ui->cmbModbusMode->currentIndex();

    if (connect) { //RTU
        if (ui->cmbModbusMode->currentIndex() == EUtils::RTU) {
            m_modbus->setSlave(ui->sbSlaveID->value());
            m_modbus->modbusConnectRTU(m_modbusCommSettings->serialPortName(),
                                        m_modbusCommSettings->baud().toInt(),
                                        EUtils::parity(m_modbusCommSettings->parity()),
                                        m_modbusCommSettings->dataBits().toInt(),
                                        m_modbusCommSettings->stopBits().toInt(),
                                        m_modbusCommSettings->timeOut().toInt()
                                        );
        }
        else { //TCP
            m_modbus->modbusConnectTCP(m_modbusCommSettings->slaveIP(),
                                       m_modbusCommSettings->TCPPort().toInt(),
                                       m_modbusCommSettings->timeOut().toInt());
        }
    }
    else { //Disconnect
        m_modbus->modbusDisConnect();
        ui->actionScan->setChecked(false);
    }

    updateStatusBar();

    //Update UI
    ui->actionLoad_Session->setEnabled(!m_modbus->isConnected());
    ui->actionSave_Session->setEnabled(!m_modbus->isConnected());
    ui->actionConnect->setChecked(m_modbus->isConnected());
    ui->actionRead_Write->setEnabled(m_modbus->isConnected());
    ui->actionScan->setEnabled(m_modbus->isConnected());
    ui->cmbModbusMode->setEnabled(!m_modbus->isConnected());

 }

void MainWindow::showHeaders(bool value)
{
    QLOG_TRACE()<<  "Show Headers = " << value;

    if (value){
        ui->tblRegisters->horizontalHeader()->show();
        ui->tblRegisters->verticalHeader()->show();
    }
    else {
        ui->tblRegisters->horizontalHeader()->hide();
        ui->tblRegisters->verticalHeader()->hide();
    }

}

 void MainWindow::refreshView()
 {

     ui->tblRegisters->resizeColumnsToContents();

     m_statusPackets->setText(tr("Packets : ") + QString("%1").arg(m_modbus->packets()));
     m_statusErrors->setText(tr("Errors : ") + QString("%1").arg(m_modbus->errors()));

 }

void MainWindow::loadSession()
{
QString fName;

     QLOG_DEBUG() << "session_load_requested";
     fName = QFileDialog::getOpenFileName(this,
                                          "Load Session file",
                                          "",
                                          "Session Files (*.ses);;All Files (*.*)");
    //check
     if (fName != ""){
         m_modbusCommSettings->loadSession(fName);
         //Update UI
         ui->sbStartAddress->setMinimum(m_modbusCommSettings->baseAddr().toInt());
         ui->cmbFrmt->setCurrentIndex(m_modbusCommSettings->frmt());
         ui->sbPrecision->setValue(m_modbusCommSettings->floatPrecision());
         ui->cmbFunctionCode->setCurrentIndex(m_modbusCommSettings->functionCode());
         ui->cmbModbusMode->setCurrentIndex(m_modbusCommSettings->modbusMode());
         ui->sbSlaveID->setValue(m_modbusCommSettings->slaveID());
         ui->spInterval->setValue(m_modbusCommSettings->scanRate());
         ui->sbStartAddress->setValue(m_modbusCommSettings->startAddr());
         ui->sbNoOfRegs->setValue(m_modbusCommSettings->noOfRegs());
         updateStatusBar();
         refreshView();
         QMessageBox::information(this, "QModMaster", "Load session file : " + fName);
     }
     else {
         QLOG_DEBUG() << "session_load_cancelled";
         QMessageBox::information(this, "QModMaster", "Cancel operation Or no file selected");
     }

}

void MainWindow::saveSession()
{
QString fName;

     QLOG_DEBUG() << "session_save_requested";
     fName = QFileDialog::getSaveFileName(this,
                                          "Save Session file",
                                          "",
                                          "Session Files (*.ses)");

     //check
     if (fName != ""){
         m_modbusCommSettings->saveSession(fName);
         QMessageBox::information(this, "QModMaster", "Save session file : " + fName);
     }
     else {
         QLOG_DEBUG() << "session_save_cancelled";
         QMessageBox::information(this, "QModMaster", "Cancel operation Or no file selected");
     }

}
void MainWindow::showUpInfoBar(QString message, InfoBar::InfoType type)
{
    ui->infobar->show(message, type);
}

void MainWindow::hideInfoBar()
{
    ui->infobar->hide();
}

void MainWindow::changeEvent(QEvent* event)
{
    QMainWindow::changeEvent(event);
}




