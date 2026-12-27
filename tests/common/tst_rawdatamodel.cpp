#include <QtTest/QtTest>

#include "rawdatamodel.h"

class TestRawDataModel : public QObject
{
    Q_OBJECT
private slots:
    void defaultsAndDisabledInsertion();
    void enableDisableToggle();
    void maxLinesTrimming();
    void zeroMaximumIsUnlimited();
    void clearRemovesLines();
};

void TestRawDataModel::defaultsAndDisabledInsertion()
{
    RawDataModel model;
    QCOMPARE(model.maxNoOfLines(), 0);
    QVERIFY(!model.isAddLinesEnabled());
    QCOMPARE(model.model->rowCount(), 0);

    model.addLine(QStringLiteral("line"));
    QCOMPARE(model.model->rowCount(), 0);
    QCOMPARE(model.model->stringList().size(), 0);
}

void TestRawDataModel::enableDisableToggle()
{
    RawDataModel model;
    model.enableAddLines(true);
    QVERIFY(model.isAddLinesEnabled());
    model.addLine(QStringLiteral("one"));
    model.addLine(QStringLiteral("two"));
    QCOMPARE(model.model->rowCount(), 2);
    QCOMPARE(model.model->stringList().at(0), QStringLiteral("one"));
    QCOMPARE(model.model->stringList().at(1), QStringLiteral("two"));

    model.enableAddLines(false);
    model.addLine(QStringLiteral("ignored"));
    QCOMPARE(model.model->rowCount(), 2);
    QCOMPARE(model.model->stringList().last(), QStringLiteral("two"));

    model.enableAddLines(true);
    model.addLine(QStringLiteral("three"));
    QCOMPARE(model.model->rowCount(), 3);
    QCOMPARE(model.model->stringList().last(), QStringLiteral("three"));
}

void TestRawDataModel::maxLinesTrimming()
{
    RawDataModel model;
    model.enableAddLines(true);
    model.setMaxNoOfLines(3);
    for (int i = 0; i < 6; ++i)
        model.addLine(QStringLiteral("line %1").arg(i));

    QCOMPARE(model.model->rowCount(), 3);
    const QStringList lines = model.model->stringList();
    QCOMPARE(lines.at(0), QStringLiteral("line 3"));
    QCOMPARE(lines.at(1), QStringLiteral("line 4"));
    QCOMPARE(lines.at(2), QStringLiteral("line 5"));
}

void TestRawDataModel::zeroMaximumIsUnlimited()
{
    RawDataModel model;
    model.enableAddLines(true);
    model.setMaxNoOfLines(0);
    for (int i = 0; i < 150; ++i)
        model.addLine(QStringLiteral("line %1").arg(i));

    QCOMPARE(model.model->rowCount(), 150);
    QCOMPARE(model.model->stringList().first(), QStringLiteral("line 0"));
    QCOMPARE(model.model->stringList().last(), QStringLiteral("line 149"));
}

void TestRawDataModel::clearRemovesLines()
{
    RawDataModel model;
    model.enableAddLines(true);
    model.addLine(QStringLiteral("a"));
    model.addLine(QStringLiteral("b"));
    QCOMPARE(model.model->rowCount(), 2);

    model.clear();
    QCOMPARE(model.model->rowCount(), 0);
    QCOMPARE(model.model->stringList().size(), 0);

    model.addLine(QStringLiteral("c"));
    QCOMPARE(model.model->rowCount(), 1);
    QCOMPARE(model.model->stringList().at(0), QStringLiteral("c"));
}

QTEST_MAIN(TestRawDataModel)
#include "tst_rawdatamodel.moc"
