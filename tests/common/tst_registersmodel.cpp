#include <QtTest/QtTest>
#include <QSignalSpy>
#include <QBrush>

#include "eutils.h"
#include "registersmodel.h"
#include "adaptertestfixture.h"

class TestRegistersModel : public QObject
{
    Q_OBJECT
private slots:
    void defaults();
    void scalarLayouts();
    void floatLayouts();
    void formatAndSignednessConversions();
    void floatEndiannessAndPrecision();
    void parseAwareAccessors();
    void failureMarkingAndRefresh();
    void clearAndSignalBehavior();
    void tooltipsAndAddressBase();
    void zeroAndNegativeCounts();
};

void TestRegistersModel::defaults()
{
    RegistersModel model;
    QCOMPARE(model.getFrmt(), int(EUtils::Dec));
    QCOMPARE(model.getEndian(), int(EUtils::Little));
    QVERIFY(model.itemDelegate() != nullptr);
    QCOMPARE(model.model->rowCount(), 0);
    QCOMPARE(model.model->columnCount(), 0);
    QCOMPARE(model.strValue(0), QStringLiteral("-/-"));
    QCOMPARE(model.value(0), -1);
}

void TestRegistersModel::scalarLayouts()
{
    for (int count : {1, 10, 11, 125}) {
        RegistersModel model;
        model.setIs16Bit(true);
        model.setFrmt(EUtils::Dec);
        model.addItems(0, count, true);

        const int expectedRows = (count + 9) / 10;
        QCOMPARE(model.model->rowCount(), expectedRows);
        QCOMPARE(model.model->columnCount(), count == 1 ? 1 : 10);

        for (int idx = 0; idx < count; ++idx) {
            const int row = count == 1 ? 0 : idx / 10;
            const int col = count == 1 ? 0 : idx % 10;
            const QModelIndex index = model.model->index(row, col);
            QCOMPARE(model.model->data(index, Qt::DisplayRole).toString(), QStringLiteral("-"));
            QVERIFY(model.model->flags(index) & Qt::ItemIsEditable);
            QCOMPARE(model.strValue(idx), QStringLiteral("-"));
        }

        if (count > 1) {
            const int lastCell = expectedRows * 10 - 1;
            if (lastCell >= count) {
                const int row = lastCell / 10;
                const int col = lastCell % 10;
                const QModelIndex placeholder = model.model->index(row, col);
                QCOMPARE(model.model->data(placeholder, Qt::DisplayRole).toString(),
                         QStringLiteral("x"));
                QVERIFY(!(model.model->flags(placeholder) & Qt::ItemIsEditable));
                QCOMPARE(model.model->data(placeholder, Qt::ForegroundRole).value<QBrush>().color(),
                         QColor(Qt::red));
                QCOMPARE(model.model->data(placeholder, Qt::BackgroundRole).value<QBrush>().color(),
                         QColor(Qt::lightGray));
            }
        }

        // Placeholder/out-of-range access is safe.
        QCOMPARE(model.strValue(count), QStringLiteral("-/-"));
        int parsed = 123;
        QVERIFY(!model.parsedValue(count, &parsed));
        QCOMPARE(model.value(count), -1);
    }
}

void TestRegistersModel::floatLayouts()
{
    struct Case { int count; int cells; int rows; };
    const QList<Case> cases = {
        {2, 1, 1}, {4, 2, 1}, {20, 10, 1}, {22, 11, 2}, {40, 20, 2}
    };

    for (const Case &c : cases) {
        RegistersModel model;
        model.setIs16Bit(true);
        model.setFrmt(EUtils::Float);
        model.addItems(100, c.count, true);

        QCOMPARE(model.model->rowCount(), c.rows);
        QCOMPARE(model.model->columnCount(), 10);
        QCOMPARE(model.model->horizontalHeaderItem(0)->text(), QStringLiteral("+00"));
        QCOMPARE(model.model->horizontalHeaderItem(9)->text(), QStringLiteral("+18"));
        for (int row = 0; row < c.rows; ++row) {
            QCOMPARE(model.model->headerData(row, Qt::Vertical).toString(),
                     QString("%1").arg(100 + row * 20, 2, 10, QLatin1Char('0')));
        }

        for (int cell = 0; cell < c.rows * 10; ++cell) {
            const int row = cell / 10;
            const int col = cell % 10;
            const QModelIndex index = model.model->index(row, col);
            if (cell < c.cells) {
                QCOMPARE(model.model->data(index, Qt::DisplayRole).toString(), QStringLiteral("-"));
                QVERIFY(model.model->flags(index) & Qt::ItemIsEditable);
            } else {
                QCOMPARE(model.model->data(index, Qt::DisplayRole).toString(), QStringLiteral("x"));
                QVERIFY(!(model.model->flags(index) & Qt::ItemIsEditable));
            }
        }
        float unused = 0.0f;
        QVERIFY(!model.parsedFloatValue(c.cells, &unused));
    }
}

void TestRegistersModel::formatAndSignednessConversions()
{
    RegistersModel model;
    model.setIs16Bit(true);
    model.setFrmt(EUtils::Dec);
    model.addItems(0, 4, true);

    model.setValue(0, 0);
    model.setValue(1, 65535);
    model.setValue(2, 0xABCD);
    model.setValue(3, 1);
    QCOMPARE(model.strValue(0), QStringLiteral("0"));
    QCOMPARE(model.strValue(1), QStringLiteral("65535"));
    QCOMPARE(model.strValue(2), QStringLiteral("43981"));
    QCOMPARE(model.strValue(3), QStringLiteral("1"));

    model.setIsSigned(true);
    QCOMPARE(model.strValue(0), QStringLiteral("0"));
    QCOMPARE(model.strValue(1), QStringLiteral("-1"));
    QCOMPARE(model.strValue(2), QString::number(static_cast<qint16>(0xABCD)));
    QCOMPARE(model.strValue(3), QStringLiteral("1"));
    model.setValue(3, -1);
    QCOMPARE(model.strValue(3), QStringLiteral("-1"));

    model.setFrmt(EUtils::Hex);
    QCOMPARE(model.getFrmt(), int(EUtils::Hex));
    QCOMPARE(model.strValue(0), QStringLiteral("0000"));
    QCOMPARE(model.strValue(1), QStringLiteral("FFFF"));
    QCOMPARE(model.strValue(2), QStringLiteral("ABCD"));
    QCOMPARE(model.strValue(3), QStringLiteral("FFFF"));

    model.setFrmt(EUtils::Bin);
    QCOMPARE(model.strValue(0), QStringLiteral("0000000000000000"));
    QCOMPARE(model.strValue(1), QStringLiteral("1111111111111111"));
    QCOMPARE(model.strValue(2), QStringLiteral("1010101111001101"));

    // Existing placeholder cells remain placeholders on format change.
    RegistersModel placeholderModel;
    placeholderModel.setIs16Bit(true);
    placeholderModel.setFrmt(EUtils::Dec);
    placeholderModel.addItems(0, 3, true);
    placeholderModel.setFrmt(EUtils::Hex);
    QCOMPARE(placeholderModel.strValue(0), QStringLiteral("-"));
    QCOMPARE(placeholderModel.model->index(0, 3).data().toString(), QStringLiteral("x"));
}

void TestRegistersModel::floatEndiannessAndPrecision()
{
    RegistersModel model;
    model.setIs16Bit(true);
    model.setFrmt(EUtils::Float);
    model.setFloatPrecision(3);
    model.addItems(0, 4, true);

    model.setEndian(EUtils::Little);
    auto little = registersForFloat(1.5f, EUtils::Little);
    model.setValue32(0, little.first, little.second);
    QCOMPARE(model.strValue(0), QStringLiteral("1.5"));

    model.setEndian(EUtils::Big);
    auto big = registersForFloat(1.5f, EUtils::Big);
    model.setValue32(1, big.first, big.second);
    QCOMPARE(model.strValue(1), QStringLiteral("1.5"));

    model.setFloatPrecision(5);
    auto value = registersForFloat(1.23456f, EUtils::Little);
    model.setEndian(EUtils::Little);
    model.setValue32(0, value.first, value.second);
    QCOMPARE(model.strValue(0), QStringLiteral("1.2346"));
    model.setFloatPrecision(2);
    model.setValue32(0, value.first, value.second);
    QCOMPARE(model.strValue(0), QStringLiteral("1.2"));
}

void TestRegistersModel::parseAwareAccessors()
{
    RegistersModel model;
    model.setIs16Bit(true);
    model.setFrmt(EUtils::Dec);
    model.setIsSigned(false);
    model.addItems(0, 4, true);

    auto setText = [&model](int idx, const QString &text) {
        model.model->setData(model.model->index(0, idx), text, Qt::DisplayRole);
    };
    int initialValue = 0;
    QCOMPARE(model.strValue(0), QStringLiteral("-"));
    QVERIFY(!model.parsedValue(0, &initialValue));

    setText(0, QStringLiteral("123"));
    setText(1, QStringLiteral("-1"));
    setText(2, QStringLiteral("-/-"));
    setText(3, QStringLiteral(""));

    int value = 0;
    QVERIFY(model.parsedValue(0, &value));
    QCOMPARE(value, 123);
    QCOMPARE(model.value(0), 123);
    QVERIFY(!model.parsedValue(1, &value));
    QCOMPARE(model.value(1), -1);
    QVERIFY(!model.parsedValue(2, &value));
    QVERIFY(!model.parsedValue(3, &value));
    QVERIFY(!model.parsedValue(-1, &value));
    QVERIFY(!model.parsedValue(4, &value));
    QVERIFY(!model.parsedValue(0, nullptr));

    model.setIsSigned(true);
    setText(1, QStringLiteral("-1"));
    QVERIFY(model.parsedValue(1, &value));
    QCOMPARE(value, -1);
    QCOMPARE(model.value(1), -1);
    setText(0, QStringLiteral(" 42 "));
    QVERIFY(model.parsedValue(0, &value));
    QCOMPARE(value, 42);
    setText(0, QStringLiteral("42x"));
    QVERIFY(!model.parsedValue(0, &value));

    RegistersModel floatModel;
    floatModel.setIs16Bit(true);
    floatModel.setFrmt(EUtils::Float);
    floatModel.addItems(0, 4, true);
    floatModel.model->setData(floatModel.model->index(0, 0), QStringLiteral("1.5"), Qt::DisplayRole);
    floatModel.model->setData(floatModel.model->index(0, 1), QStringLiteral("-2.5"), Qt::DisplayRole);
    float parsedFloat = 0.0f;
    QVERIFY(floatModel.parsedFloatValue(0, &parsedFloat));
    QCOMPARE(parsedFloat, 1.5f);
    QCOMPARE(floatModel.floatValue(0), 1.5f);
    QVERIFY(floatModel.parsedFloatValue(1, &parsedFloat));
    QCOMPARE(parsedFloat, -2.5f);

    floatModel.model->setData(floatModel.model->index(0, 0), QStringLiteral("-/-"), Qt::DisplayRole);
    QVERIFY(!floatModel.parsedFloatValue(0, &parsedFloat));
    floatModel.model->setData(floatModel.model->index(0, 0), QStringLiteral("abc"), Qt::DisplayRole);
    QVERIFY(!floatModel.parsedFloatValue(0, &parsedFloat));
    floatModel.model->setData(floatModel.model->index(0, 0), QString(), Qt::DisplayRole);
    QVERIFY(!floatModel.parsedFloatValue(0, &parsedFloat));
    QVERIFY(!floatModel.parsedFloatValue(2, &parsedFloat));
    QVERIFY(!floatModel.parsedFloatValue(-1, &parsedFloat));
    QVERIFY(!floatModel.parsedValue(0, &value));
}

void TestRegistersModel::failureMarkingAndRefresh()
{
    RegistersModel model;
    model.setIs16Bit(true);
    model.setFrmt(EUtils::Dec);
    model.addItems(0, 3, true);
    model.setValue(0, 11);
    model.setValue(1, 22);
    model.setValue(2, 33);

    QSignalSpy refreshSpy(&model, &RegistersModel::refreshView);
    model.setNoValidValues();
    QCOMPARE(refreshSpy.count(), 1);

    for (int idx = 0; idx < 3; ++idx) {
        QCOMPARE(model.strValue(idx), QStringLiteral("-/-"));
        const int row = idx / 10;
        const int col = idx % 10;
        const QModelIndex index = model.model->index(row, col);
        QCOMPARE(model.model->data(index, Qt::ForegroundRole).value<QBrush>().color(),
                 QColor(Qt::red));
        QVERIFY(!model.parsedValue(idx, nullptr));
    }
    QCOMPARE(model.model->index(0, 3).data().toString(), QStringLiteral("x"));

    model.setValue(0, 44);
    QCOMPARE(model.strValue(0), QStringLiteral("44"));
    QCOMPARE(model.model->index(0, 0).data(Qt::ForegroundRole).value<QBrush>().color(),
             QColor(Qt::black));

    RegistersModel floatModel;
    floatModel.setIs16Bit(true);
    floatModel.setFrmt(EUtils::Float);
    floatModel.addItems(0, 4, true);
    QSignalSpy floatRefreshSpy(&floatModel, &RegistersModel::refreshView);
    floatModel.setNoValidValues();
    QCOMPARE(floatRefreshSpy.count(), 1);
    QCOMPARE(floatModel.strValue(0), QStringLiteral("-/-"));
    QCOMPARE(floatModel.strValue(1), QStringLiteral("-/-"));
    QCOMPARE(floatModel.model->index(0, 2).data().toString(), QStringLiteral("x"));
}

void TestRegistersModel::clearAndSignalBehavior()
{
    RegistersModel model;
    model.setIs16Bit(true);
    model.setFrmt(EUtils::Dec);
    QSignalSpy refreshSpy(&model, &RegistersModel::refreshView);

    model.addItems(0, 5, true);
    QCOMPARE(refreshSpy.count(), 1);
    QCOMPARE(model.model->rowCount(), 1);

    model.clear();
    QCOMPARE(refreshSpy.count(), 2);
    QCOMPARE(model.model->rowCount(), 0);
    QCOMPARE(model.model->columnCount(), 0);
    QCOMPARE(model.strValue(0), QStringLiteral("-/-"));
    QVERIFY(!model.parsedValue(0, nullptr));
    QCOMPARE(model.value(0), -1);

    refreshSpy.clear();
    model.addItems(0, 2, true);
    QCOMPARE(refreshSpy.count(), 1);
    refreshSpy.clear();
    model.setFrmt(EUtils::Hex);
    QCOMPARE(refreshSpy.count(), 1);
    refreshSpy.clear();
    model.setIsSigned(true);
    QCOMPARE(refreshSpy.count(), 1);
    refreshSpy.clear();
    model.setNoValidValues();
    QCOMPARE(refreshSpy.count(), 1);
    refreshSpy.clear();
    model.setStartAddrBase(16);
    QCOMPARE(refreshSpy.count(), 1);
}

void TestRegistersModel::tooltipsAndAddressBase()
{
    RegistersModel model;
    model.setIs16Bit(true);
    model.setFrmt(EUtils::Dec);
    model.addItems(100, 2, true);
    model.setValue(0, 10);
    model.setValue(1, 10);

    QCOMPARE(model.model->index(0, 0).data(Qt::ToolTipRole).toString(),
             QStringLiteral("ADDRESS : 100"));
    QCOMPARE(model.model->index(0, 1).data(Qt::ToolTipRole).toString(),
             QStringLiteral("ADDRESS : 101"));

    model.setStartAddrBase(16);
    QCOMPARE(model.model->index(0, 0).data(Qt::ToolTipRole).toString(),
             QStringLiteral("ADDRESS : 64"));
    QCOMPARE(model.model->index(0, 1).data(Qt::ToolTipRole).toString(),
             QStringLiteral("ADDRESS : 65"));

    RegistersModel floatModel;
    floatModel.setIs16Bit(true);
    floatModel.setFrmt(EUtils::Float);
    floatModel.addItems(100, 4, true);
    const auto words = registersForFloat(1.5f, EUtils::Little);
    floatModel.setValue32(0, words.first, words.second);
    floatModel.setValue32(1, words.first, words.second);
    QCOMPARE(floatModel.model->index(0, 0).data(Qt::ToolTipRole).toString(),
             QStringLiteral("ADDRESS : 100"));
    QCOMPARE(floatModel.model->index(0, 1).data(Qt::ToolTipRole).toString(),
             QStringLiteral("ADDRESS : 102"));
    floatModel.setStartAddrBase(16);
    QCOMPARE(floatModel.model->index(0, 1).data(Qt::ToolTipRole).toString(),
             QStringLiteral("ADDRESS : 66"));
}

void TestRegistersModel::zeroAndNegativeCounts()
{
    RegistersModel model;
    model.setFrmt(EUtils::Dec);
    model.addItems(0, 0, true);
    QCOMPARE(model.model->rowCount(), 0);
    QCOMPARE(model.strValue(0), QStringLiteral("-/-"));
    QVERIFY(!model.parsedValue(0, nullptr));

    QSignalSpy refreshSpy(&model, &RegistersModel::refreshView);
    model.setNoValidValues();
    QCOMPARE(refreshSpy.count(), 1);
    model.setValue(0, 1);
    model.setValue32(0, 0, 0);
    model.addItems(0, -5, true);
    QCOMPARE(model.model->rowCount(), 0);
    QCOMPARE(model.strValue(0), QStringLiteral("-/-"));
}

QTEST_MAIN(TestRegistersModel)
#include "tst_registersmodel.moc"
