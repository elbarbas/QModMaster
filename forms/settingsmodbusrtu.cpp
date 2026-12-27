#include <QtDebug>
#include <QDir>
#ifdef Q_OS_WIN32
#include <windows.h>
#endif
#include "settingsmodbusrtu.h"
#include "ui_settingsmodbusrtu.h"

SettingsModbusRTU::SettingsModbusRTU(QWidget *parent,ModbusCommSettings * settings) :
    QDialog(parent),
    ui(new Ui::SettingsModbusRTU),
    m_settings(settings)
{
    ui->setupUi(this);

    // Combine serial device + port into a single editable combo box.
    ui->cmbDev->setEditable(true);

    connect(ui->buttonBox,SIGNAL(accepted()),this,SLOT(changesAccepted()));

}

SettingsModbusRTU::~SettingsModbusRTU()
{
    delete ui;
}

void SettingsModbusRTU::populateSerialPorts()
{
    const QString current = (m_settings != NULL) ? m_settings->serialPortName() : QString();
    ui->cmbDev->clear();

#ifdef Q_OS_WIN32
    for (int i = 1; i <= 256; ++i) {
        QString name = (i > 9) ? QStringLiteral("\\\\.\\COM%1").arg(i)
                               : QStringLiteral("COM%1").arg(i);
        HANDLE h = CreateFileW(reinterpret_cast<LPCWSTR>(name.utf16()),
                               GENERIC_READ | GENERIC_WRITE, 0, NULL,
                               OPEN_EXISTING, 0, NULL);
        if (h != INVALID_HANDLE_VALUE) {
            CloseHandle(h);
            ui->cmbDev->addItem((i > 9) ? QStringLiteral("COM%1").arg(i)
                                        : QStringLiteral("COM%1").arg(i));
        }
    }
#else
    QDir devDir(QStringLiteral("/dev"));
    QStringList filters;
    filters << QStringLiteral("ttyS*") << QStringLiteral("ttyUSB*")
            << QStringLiteral("ttyACM*") << QStringLiteral("ttyAMA*")
            << QStringLiteral("rfcomm*");
    QStringList ports = devDir.entryList(filters, QDir::System | QDir::Files, QDir::Name);
    for (const QString &p : ports) {
        ui->cmbDev->addItem(QStringLiteral("/dev/%1").arg(p));
    }
#endif

    if (!current.isEmpty() && ui->cmbDev->findText(current) < 0) {
        ui->cmbDev->addItem(current);
    }
    ui->cmbDev->setCurrentText(current);
}

void SettingsModbusRTU::showEvent(QShowEvent * event)
{
    QDialog::showEvent(event);

    //Load Settings
    ui->cmbDataBits->setEnabled(!modbus_connected);
    ui->cmbBaud->setEnabled(!modbus_connected);
    ui->cmbDev->setEnabled(!modbus_connected);
    ui->cmbParity->setEnabled(!modbus_connected);
    ui->cmbStopBits->setEnabled(!modbus_connected);
    if (m_settings != NULL) {

        populateSerialPorts();
        ui->cmbBaud->setCurrentIndex(ui->cmbBaud->findText(m_settings->baud()));
        ui->cmbDataBits->setCurrentIndex(ui->cmbDataBits->findText(m_settings->dataBits()));
        ui->cmbStopBits->setCurrentIndex(ui->cmbStopBits->findText(m_settings->stopBits()));
        ui->cmbParity->setCurrentIndex(ui->cmbParity->findText(m_settings->parity()));
    }


}

void SettingsModbusRTU::changesAccepted()
{

    //Save Settings
    if (m_settings != NULL) {

        m_settings->setSerialPort(ui->cmbDev->currentText());
        m_settings->setBaud(ui->cmbBaud->currentText());
        m_settings->setDataBits(ui->cmbDataBits->currentText());
        m_settings->setStopBits(ui->cmbStopBits->currentText());
        m_settings->setParity(ui->cmbParity->currentText());
    }

}
