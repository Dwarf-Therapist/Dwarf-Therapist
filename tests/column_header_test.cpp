#include "dwarftherapist.h"
#include "optionsmenu.h"
#include "rotatedheader.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDirIterator>
#include <QFontDatabase>
#include <QHelpEvent>
#include <QPushButton>
#include <QScrollBar>
#include <QSettings>
#include <QSignalSpy>
#include <QStandardItemModel>
#include <QStandardPaths>
#include <QTabWidget>
#include <QTableView>
#include <QTest>
#include <QToolTip>
#include <QtMath>

// The Windows offscreen platform may start with an empty font database.
static QString testFont() {
    QFontDatabase db;
    QStringList families = db.families(QFontDatabase::Latin);
    if (!families.isEmpty())
        return families.first();
    for (const QString &dir : QStandardPaths::standardLocations(QStandardPaths::FontsLocation)) {
        QDirIterator fonts(dir, {"*.ttf", "*.otf", "*.ttc"}, QDir::Files, QDirIterator::Subdirectories);
        while (fonts.hasNext()) {
            if (QFontDatabase::addApplicationFont(fonts.next()) >= 0) {
                families = db.families(QFontDatabase::Latin);
                if (!families.isEmpty())
                    return families.first();
            }
        }
    }
    return {};
}

// Compare two renders differing only in one label. Geometry assertions then
// use the actual painted glyphs, independently of the header's hit-test math.
static QRect labelBounds(RotatedHeader *header, QStandardItemModel &model, int column) {
    const QVariant title = model.headerData(column, Qt::Horizontal);
    const QPixmap original = header->viewport()->grab();
    model.setHeaderData(column, Qt::Horizontal, QString());
    const QImage blank = header->viewport()->grab().toImage().convertToFormat(QImage::Format_RGB32);
    model.setHeaderData(column, Qt::Horizontal, title);
    const QImage text = original.toImage().convertToFormat(QImage::Format_RGB32);
    QRect bounds;
    for (int y = 0; y < text.height(); ++y) {
        for (int x = 0; x < text.width(); ++x) {
            if (qAbs(qGray(text.pixel(x, y)) - qGray(blank.pixel(x, y))) > 30) {
                const qreal scale = original.devicePixelRatioF();
                bounds |= QRect(qFloor(x / scale), qFloor(y / scale), 1, 1);
            }
        }
    }
    return bounds;
}

class ColumnHeaderTest : public QObject {
    Q_OBJECT
private slots:
    void gridOptions() {
        auto dialog = DT->get_options_menu();
        auto angle = dialog->findChild<QComboBox *>("cb_header_angle");
        auto direction = dialog->findChild<QCheckBox *>("cb_header_text_direction");
        auto buttons = dialog->findChild<QDialogButtonBox *>("buttonBox");
        auto tabs = dialog->findChild<QTabWidget *>("tabWidget");
        auto defaults = dialog->findChild<QPushButton *>("btn_restore_defaults");
        QVERIFY(angle && direction && buttons && tabs && defaults);
        tabs->setCurrentWidget(tabs->findChild<QWidget *>("tab_grid_options"));
        dialog->show();
        QVERIFY(angle->isVisible());
        QCOMPARE(angle->currentData().toInt(), 90);
        QVERIFY(direction->isEnabled() && direction->isChecked());
        QTest::keyClick(angle, Qt::Key_End);
        QCOMPARE(angle->currentData().toInt(), 45);
        QVERIFY(!direction->isEnabled());
        QTest::mouseClick(buttons->button(QDialogButtonBox::Cancel), Qt::LeftButton);
        dialog->show();
        QCOMPARE(angle->currentData().toInt(), 90);
        QVERIFY(direction->isEnabled() && direction->isChecked());
        QTest::keyClick(angle, Qt::Key_End);
        QSignalSpy changed(DT, &DwarfTherapist::settings_changed);
        QTest::mouseClick(buttons->button(QDialogButtonBox::Ok), Qt::LeftButton);
        QVERIFY(changed.count() > 0);
        DT->user_settings()->sync();
        QSettings saved(DT->user_settings()->fileName(), QSettings::IniFormat);
        QCOMPARE(saved.value("options/grid/header_angle").toInt(), 45);
        QVERIFY(saved.value("options/grid/header_text_bottom").toBool());
        dialog->show();
        QTest::mouseClick(defaults, Qt::LeftButton);
        QCOMPARE(angle->currentData().toInt(), 90);
        QTest::mouseClick(buttons->button(QDialogButtonBox::Cancel), Qt::LeftButton);
        QCOMPARE(angle->currentData().toInt(), 45);
    }

    void diagonalLabels() {
        const QString family = testFont();
        QVERIFY2(!family.isEmpty(), "A Latin text font is required for the paint test");
        DT->user_settings()->setValue("options/grid/header_font", QFont(family, 10));
        DT->user_settings()->setValue("options/grid/header_angle", 45);
        const int target = 6, spacer = 4, last = 24;
        QStandardItemModel model(1, last + 1);
        for (int i = 1; i <= last; ++i) {
            model.setHeaderData(i, Qt::Horizontal, "Spatial Awareness");
            model.setHeaderData(i, Qt::Horizontal, QColor(Qt::white), Qt::BackgroundRole);
            model.setHeaderData(i, Qt::Horizontal, QString::number(i), Qt::ToolTipRole);
        }
        QTableView view;
        auto header = new RotatedHeader(Qt::Horizontal, &view);
        view.setHorizontalHeader(header);
        view.setModel(&model);
        view.setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
        header->set_index_as_spacer(spacer);
        header->read_settings();
        header->resizeSection(0, 140);
        header->resizeSection(spacer, 5);
        view.resize(420, 290);
        view.show();
        QApplication::processEvents();
        const QRect ink = labelBounds(header, model, target);
        QVERIFY(ink.width() > header->sectionSize(target));
        QVERIFY(qAbs(ink.width() - ink.height()) < ink.width() / 4);
        QVERIFY(ink.center().x() < header->sectionViewportPosition(target));
        QSignalSpy clicked(header, &QHeaderView::sectionClicked);
        QTest::mouseClick(header->viewport(), Qt::LeftButton, Qt::NoModifier, ink.center());
        QCOMPARE(clicked.count(), 1);
        QCOMPARE(clicked.takeFirst().first().toInt(), target);
        QHelpEvent help(QEvent::ToolTip, ink.center(), header->viewport()->mapToGlobal(ink.center()));
        QApplication::sendEvent(header->viewport(), &help);
        QCOMPARE(QToolTip::text(), QString::number(target));
        QToolTip::hideText();
        QVERIFY(labelBounds(header, model, spacer).isEmpty());
        QCOMPARE(header->sectionSize(spacer), 5);
        auto scroll = view.horizontalScrollBar();
        QVERIFY(scroll->maximum() > 0);
        scroll->setValue(scroll->maximum());
        QApplication::processEvents();
        const QRect end = labelBounds(header, model, last);
        QVERIFY(qAbs(end.height() - ink.height()) <= 2);
        QTest::mouseClick(header->viewport(), Qt::LeftButton, Qt::NoModifier, end.center());
        QCOMPARE(clicked.count(), 1);
        QCOMPARE(clicked.takeFirst().first().toInt(), last);
        const int height = header->sizeHint().height();
        DT->user_settings()->setValue("options/grid/header_font", QFont(family, 16));
        DT->emit_settings_changed();
        QVERIFY(header->sizeHint().height() > height);
        QCOMPARE(header->sectionSize(spacer), 5);
        DT->user_settings()->setValue("options/grid/header_angle", 90);
        DT->emit_settings_changed();
        QApplication::processEvents();
        scroll->setValue(scroll->maximum());
        const QRect vertical = labelBounds(header, model, last);
        QVERIFY(vertical.height() > 2 * vertical.width());
    }
};

int main(int argc, char **argv) {
    // The CTest driver provides private settings with startup connections disabled.
    if (argc < 3 || qstrcmp(argv[argc - 2], "--devmode") != 0) {
        qWarning("Run the column header regression through CTest.");
        return 1;
    }
    QApplication::setAttribute(Qt::AA_EnableHighDpiScaling);
    DwarfTherapist app(argc, argv);
    ColumnHeaderTest tests;
    return QTest::qExec(&tests, 1, argv);
}

#include "column_header_test.moc"
