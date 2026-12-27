#include <QtTest/QtTest>
#include <QLineEdit>
#include <QSpinBox>
#include <QSignalSpy>
#include <QStandardItemModel>

#include "eutils.h"
#include "registersdatadelegate.h"

class TestRegistersDataDelegate : public QObject
{
    Q_OBJECT
private slots:
    void editorCreationPerFormat();
    void decimalAcceptedAndRejectedValues();
    void signedDecimalBoundaries();
    void hexAndBinaryValidation();
    void floatValidation();
    void coilSpinBoxEditing();
    void setEditorDataAndErrorSignals();
};

namespace {

void configure(RegistersDataDelegate &delegate, int format, bool is16Bit, bool isSigned,
               int precision = 3)
{
    delegate.setFrmt(format);
    delegate.setIs16Bit(is16Bit);
    delegate.setIsSigned(isSigned);
    delegate.setFloatPrecision(precision);
}

QString editData(const QStandardItemModel &model)
{
    return model.data(model.index(0, 0), Qt::EditRole).toString();
}

void setInitialValue(QStandardItemModel &model, const QString &value)
{
    model.setData(model.index(0, 0), value, Qt::EditRole);
    model.setData(model.index(0, 0), value, Qt::DisplayRole);
}

}

void TestRegistersDataDelegate::editorCreationPerFormat()
{
    RegistersDataDelegate delegate;

    delegate.setFrmt(EUtils::Bin);
    delegate.setIs16Bit(false);
    QScopedPointer<QWidget> spin(delegate.createEditor(nullptr, QStyleOptionViewItem(), QModelIndex()));
    QVERIFY(qobject_cast<QSpinBox *>(spin.data()) != nullptr);
    QCOMPARE(static_cast<QSpinBox *>(spin.data())->minimum(), 0);
    QCOMPARE(static_cast<QSpinBox *>(spin.data())->maximum(), 1);

    delegate.setFrmt(EUtils::Bin);
    delegate.setIs16Bit(true);
    QScopedPointer<QWidget> bin16(delegate.createEditor(nullptr, QStyleOptionViewItem(), QModelIndex()));
    QLineEdit *binEdit = qobject_cast<QLineEdit *>(bin16.data());
    QVERIFY(binEdit != nullptr);
    QCOMPARE(binEdit->inputMask(), QStringLiteral("bbbbbbbbbbbbbbbb"));

    delegate.setFrmt(EUtils::Dec);
    QScopedPointer<QWidget> dec(delegate.createEditor(nullptr, QStyleOptionViewItem(), QModelIndex()));
    QLineEdit *decEdit = qobject_cast<QLineEdit *>(dec.data());
    QVERIFY(decEdit != nullptr);
    QVERIFY(decEdit->validator() != nullptr);

    delegate.setFrmt(EUtils::Hex);
    QScopedPointer<QWidget> hex(delegate.createEditor(nullptr, QStyleOptionViewItem(), QModelIndex()));
    QLineEdit *hexEdit = qobject_cast<QLineEdit *>(hex.data());
    QVERIFY(hexEdit != nullptr);
    QCOMPARE(hexEdit->inputMask(), QStringLiteral("hhhh"));

    delegate.setFrmt(EUtils::Float);
    QScopedPointer<QWidget> flt(delegate.createEditor(nullptr, QStyleOptionViewItem(), QModelIndex()));
    QLineEdit *floatEdit = qobject_cast<QLineEdit *>(flt.data());
    QVERIFY(floatEdit != nullptr);
    QVERIFY(floatEdit->validator() != nullptr);
}

void TestRegistersDataDelegate::decimalAcceptedAndRejectedValues()
{
    RegistersDataDelegate delegate;
    configure(delegate, EUtils::Dec, true, false);
    QSignalSpy errorSpy(&delegate, &RegistersDataDelegate::validationError);
    QSignalSpy clearedSpy(&delegate, &RegistersDataDelegate::validationCleared);

    QStandardItemModel model(1, 1);
    QScopedPointer<QWidget> widget(delegate.createEditor(nullptr, QStyleOptionViewItem(), QModelIndex()));
    QLineEdit *editor = qobject_cast<QLineEdit *>(widget.data());
    QVERIFY(editor != nullptr);

    setInitialValue(model, QStringLiteral("old"));

    editor->setText(QStringLiteral("0"));
    delegate.setModelData(editor, &model, model.index(0, 0));
    QCOMPARE(editData(model), QStringLiteral("0"));
    QCOMPARE(clearedSpy.count(), 1);
    QCOMPARE(errorSpy.count(), 0);

    editor->setText(QStringLiteral("65535"));
    delegate.setModelData(editor, &model, model.index(0, 0));
    QCOMPARE(editData(model), QStringLiteral("65535"));
    QCOMPARE(clearedSpy.count(), 2);

    editor->setText(QStringLiteral("-1"));
    delegate.setModelData(editor, &model, model.index(0, 0));
    QCOMPARE(editData(model), QStringLiteral("65535"));
    QCOMPARE(errorSpy.count(), 1);
    QCOMPARE(clearedSpy.count(), 2);

    editor->setText(QStringLiteral("65536"));
    delegate.setModelData(editor, &model, model.index(0, 0));
    QCOMPARE(editData(model), QStringLiteral("65535"));
    QCOMPARE(errorSpy.count(), 2);

    editor->setText(QStringLiteral("abc"));
    delegate.setModelData(editor, &model, model.index(0, 0));
    QCOMPARE(editData(model), QStringLiteral("65535"));
    QCOMPARE(errorSpy.count(), 3);
    QVERIFY(!errorSpy.takeFirst().at(0).toString().isEmpty());
}

void TestRegistersDataDelegate::signedDecimalBoundaries()
{
    RegistersDataDelegate delegate;
    configure(delegate, EUtils::Dec, true, true);
    QSignalSpy errorSpy(&delegate, &RegistersDataDelegate::validationError);
    QSignalSpy clearedSpy(&delegate, &RegistersDataDelegate::validationCleared);

    QStandardItemModel model(1, 1);
    setInitialValue(model, QStringLiteral("0"));
    QScopedPointer<QWidget> widget(delegate.createEditor(nullptr, QStyleOptionViewItem(), QModelIndex()));
    QLineEdit *editor = qobject_cast<QLineEdit *>(widget.data());
    QVERIFY(editor != nullptr);

    editor->setText(QStringLiteral("-32768"));
    delegate.setModelData(editor, &model, model.index(0, 0));
    QCOMPARE(editData(model), QStringLiteral("-32768"));
    QCOMPARE(errorSpy.count(), 0);
    QCOMPARE(clearedSpy.count(), 1);

    editor->setText(QStringLiteral("32767"));
    delegate.setModelData(editor, &model, model.index(0, 0));
    QCOMPARE(editData(model), QStringLiteral("32767"));
    QCOMPARE(clearedSpy.count(), 2);

    editor->setText(QStringLiteral("-1"));
    delegate.setModelData(editor, &model, model.index(0, 0));
    QCOMPARE(editData(model), QStringLiteral("-1"));
    QCOMPARE(clearedSpy.count(), 3);

    editor->setText(QStringLiteral("-32769"));
    delegate.setModelData(editor, &model, model.index(0, 0));
    QCOMPARE(editData(model), QStringLiteral("-1"));
    QCOMPARE(errorSpy.count(), 1);

    editor->setText(QStringLiteral("32768"));
    delegate.setModelData(editor, &model, model.index(0, 0));
    QCOMPARE(editData(model), QStringLiteral("-1"));
    QCOMPARE(errorSpy.count(), 2);
}

void TestRegistersDataDelegate::hexAndBinaryValidation()
{
    {
        RegistersDataDelegate delegate;
        configure(delegate, EUtils::Hex, true, false);
        QSignalSpy errorSpy(&delegate, &RegistersDataDelegate::validationError);
        QSignalSpy clearedSpy(&delegate, &RegistersDataDelegate::validationCleared);
        QStandardItemModel model(1, 1);
        setInitialValue(model, QStringLiteral("0000"));
        QScopedPointer<QWidget> widget(delegate.createEditor(nullptr, QStyleOptionViewItem(), QModelIndex()));
        QLineEdit *editor = qobject_cast<QLineEdit *>(widget.data());
        QVERIFY(editor != nullptr);

        editor->setText(QStringLiteral("ffff"));
        if (editor->text().isEmpty())
            editor->setText(QStringLiteral("FFFF"));
        delegate.setModelData(editor, &model, model.index(0, 0));
        QCOMPARE(editData(model), QStringLiteral("FFFF"));
        QCOMPARE(errorSpy.count(), 0);
        QCOMPARE(clearedSpy.count(), 1);

        editor->setText(QString());
        delegate.setModelData(editor, &model, model.index(0, 0));
        QCOMPARE(editData(model), QStringLiteral("FFFF"));
        QCOMPARE(errorSpy.count(), 1);

        // Bypass the editor mask to exercise numeric range validation.
        QLineEdit rawEditor;
        rawEditor.setText(QStringLiteral("10000"));
        delegate.setModelData(&rawEditor, &model, model.index(0, 0));
        QCOMPARE(editData(model), QStringLiteral("FFFF"));
        QCOMPARE(errorSpy.count(), 2);
        rawEditor.setText(QStringLiteral("-1"));
        delegate.setModelData(&rawEditor, &model, model.index(0, 0));
        QCOMPARE(editData(model), QStringLiteral("FFFF"));
        QCOMPARE(errorSpy.count(), 3);
        rawEditor.setText(QStringLiteral("GG"));
        delegate.setModelData(&rawEditor, &model, model.index(0, 0));
        QCOMPARE(editData(model), QStringLiteral("FFFF"));
        QCOMPARE(errorSpy.count(), 4);
    }
    {
        RegistersDataDelegate delegate;
        configure(delegate, EUtils::Bin, true, false);
        QSignalSpy errorSpy(&delegate, &RegistersDataDelegate::validationError);
        QSignalSpy clearedSpy(&delegate, &RegistersDataDelegate::validationCleared);
        QStandardItemModel model(1, 1);
        setInitialValue(model, QStringLiteral("0000000000000000"));
        QScopedPointer<QWidget> widget(delegate.createEditor(nullptr, QStyleOptionViewItem(), QModelIndex()));
        QLineEdit *editor = qobject_cast<QLineEdit *>(widget.data());
        QVERIFY(editor != nullptr);

        editor->setText(QStringLiteral("1111111111111111"));
        delegate.setModelData(editor, &model, model.index(0, 0));
        QCOMPARE(editData(model), QStringLiteral("1111111111111111"));
        QCOMPARE(errorSpy.count(), 0);
        QCOMPARE(clearedSpy.count(), 1);

        editor->setText(QStringLiteral("0000000000000001"));
        delegate.setModelData(editor, &model, model.index(0, 0));
        QCOMPARE(editData(model), QStringLiteral("0000000000000001"));
        QCOMPARE(clearedSpy.count(), 2);

        editor->setText(QString());
        delegate.setModelData(editor, &model, model.index(0, 0));
        QCOMPARE(editData(model), QStringLiteral("0000000000000001"));
        QCOMPARE(errorSpy.count(), 1);

        QLineEdit rawEditor;
        rawEditor.setText(QStringLiteral("11111111111111111"));
        delegate.setModelData(&rawEditor, &model, model.index(0, 0));
        QCOMPARE(editData(model), QStringLiteral("0000000000000001"));
        QCOMPARE(errorSpy.count(), 2);
        rawEditor.setText(QStringLiteral("0000000000000002"));
        delegate.setModelData(&rawEditor, &model, model.index(0, 0));
        QCOMPARE(editData(model), QStringLiteral("0000000000000001"));
        QCOMPARE(errorSpy.count(), 3);
    }
}

void TestRegistersDataDelegate::floatValidation()
{
    RegistersDataDelegate delegate;
    configure(delegate, EUtils::Float, true, false, 3);
    QSignalSpy errorSpy(&delegate, &RegistersDataDelegate::validationError);
    QSignalSpy clearedSpy(&delegate, &RegistersDataDelegate::validationCleared);
    QStandardItemModel model(1, 1);
    setInitialValue(model, QStringLiteral("0"));
    QScopedPointer<QWidget> widget(delegate.createEditor(nullptr, QStyleOptionViewItem(), QModelIndex()));
    QLineEdit *editor = qobject_cast<QLineEdit *>(widget.data());
    QVERIFY(editor != nullptr);

    editor->setText(QStringLiteral("1.5"));
    delegate.setModelData(editor, &model, model.index(0, 0));
    QCOMPARE(editData(model), QStringLiteral("1.5"));
    QCOMPARE(errorSpy.count(), 0);
    QCOMPARE(clearedSpy.count(), 1);

    editor->setText(QStringLiteral("-2.25"));
    delegate.setModelData(editor, &model, model.index(0, 0));
    QCOMPARE(editData(model), QStringLiteral("-2.25"));
    QCOMPARE(clearedSpy.count(), 2);

    for (const QString &bad : {QStringLiteral(""), QStringLiteral("abc"),
                               QStringLiteral("-/-"), QStringLiteral("inf")}) {
        editor->setText(bad);
        const int before = errorSpy.count();
        delegate.setModelData(editor, &model, model.index(0, 0));
        QCOMPARE(editData(model), QStringLiteral("-2.25"));
        QCOMPARE(errorSpy.count(), before + 1);
    }
    QCOMPARE(clearedSpy.count(), 2);
}

void TestRegistersDataDelegate::coilSpinBoxEditing()
{
    RegistersDataDelegate delegate;
    configure(delegate, EUtils::Bin, false, false);
    QSignalSpy errorSpy(&delegate, &RegistersDataDelegate::validationError);
    QSignalSpy clearedSpy(&delegate, &RegistersDataDelegate::validationCleared);
    QStandardItemModel model(1, 1);
    setInitialValue(model, QStringLiteral("0"));
    QScopedPointer<QWidget> widget(delegate.createEditor(nullptr, QStyleOptionViewItem(), QModelIndex()));
    QSpinBox *editor = qobject_cast<QSpinBox *>(widget.data());
    QVERIFY(editor != nullptr);

    editor->setValue(1);
    delegate.setModelData(editor, &model, model.index(0, 0));
    QCOMPARE(editData(model), QStringLiteral("1"));
    QCOMPARE(errorSpy.count(), 0);
    QCOMPARE(clearedSpy.count(), 1);

    editor->setValue(0);
    delegate.setModelData(editor, &model, model.index(0, 0));
    QCOMPARE(editData(model), QStringLiteral("0"));
    QCOMPARE(clearedSpy.count(), 2);
}

void TestRegistersDataDelegate::setEditorDataAndErrorSignals()
{
    RegistersDataDelegate delegate;
    configure(delegate, EUtils::Dec, true, false);
    QStandardItemModel model(1, 1);
    setInitialValue(model, QStringLiteral("4321"));
    QScopedPointer<QWidget> widget(delegate.createEditor(nullptr, QStyleOptionViewItem(), QModelIndex()));
    QLineEdit *editor = qobject_cast<QLineEdit *>(widget.data());
    QVERIFY(editor != nullptr);
    delegate.setEditorData(editor, model.index(0, 0));
    QCOMPARE(editor->text(), QStringLiteral("4321"));

    configure(delegate, EUtils::Bin, false, false);
    QScopedPointer<QWidget> spinWidget(delegate.createEditor(nullptr, QStyleOptionViewItem(), QModelIndex()));
    QSpinBox *spin = qobject_cast<QSpinBox *>(spinWidget.data());
    QVERIFY(spin != nullptr);
    setInitialValue(model, QStringLiteral("1"));
    delegate.setEditorData(spin, model.index(0, 0));
    QCOMPARE(spin->value(), 1);
}

QTEST_MAIN(TestRegistersDataDelegate)
#include "tst_registersdatadelegate.moc"
