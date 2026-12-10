#include "about.h"
#include "ui_about.h"
#include "modbus-version.h"

const QString VER = "QModMaster 1.0.0";
const QString LIB_VER = LIBMODBUS_VERSION_STRING;
const QString URL = "<a href = \"http://sourceforge.net/projects/qmodmaster\">Sourceforge Project Home Page</a>";
const QString GITHUB_URL = "<a href = \"https://github.com/elbarbas/qmodmaster\">Github Project Home Page</a>";

About::About(QWidget *parent) :
    QDialog(parent),
    ui(new Ui::About)
{
    ui->setupUi(this);
    ui->lblVersion->setText(VER);
    ui->lblLibVersion->setText("libmodbus " + LIB_VER);
    ui->lblURL->setText(URL);
    ui->lblGitHubURL->setText(GITHUB_URL);
    
    // Adjust dialog size to fit content
    adjustSize();
    setMinimumSize(sizeHint());
}

About::~About()
{
    delete ui;
}
