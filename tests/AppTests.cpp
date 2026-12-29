// Tests of the application. They drive the real main window by user events: drop, sliders, buttons, dialogs

#include <QtTest>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QFileDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QMimeData>
#include <QNetworkProxy>
#include <QScrollArea>
#include <QScrollBar>
#include <QSettings>
#include <QSlider>
#include <QSpinBox>
#include <QTemporaryDir>
#include <QToolButton>

#include <atomic>
#include <cmath>
#include <functional>
#include <memory>

#include "MainWindow.h"
#include "WorkerThread.h"

class AppTests : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanup();
    void cleanupTestCase();

    void opensImagesOfAllFormats_data();
    void opensImagesOfAllFormats();
    void respectsExifOrientation();
    void keepsPhotoWhenNextFileIsBroken();
    void survivesSliderAfterBrokenFirstFile();
    void rejectsTooSmallImage();
    void opensAnotherPhotoDuringHighQuality();
    void ignoresResultOfPreviousPhoto();
    void closesDuringHighQuality();
    void neverShowsUnfinishedImage();
    void neverSendsCanceledImage();
    void allowsSaveOnlyWithResult();
    void addsExtensionWhenSaving();
    void reportsFailedSave();
    void keepsPhotoWhenHelpCloses();
    void opensExampleFromHelpWhenNothingIsOpen();
    void keepsViewCenterWhenZooming();
    void showsRealInitialValues();
    void convertsImageToMatrixAndBack();
    void appliesLinearLightSetting();
    void processesLastOfFrequentRequests();

private:
    template <class T> T* find(const char* name) {
        T* result = window->findChild<T*>(name);
        if (!result) {
            qFatal("Widget %s is not found", name);
        }
        return result;
    }
    QString path(const QString& name) { return dir.path() + "/" + name; }
    void drop(const QString& fileName);
    void setRadius(int value) { find<QSlider>("sliderRadius")->setValue(value); }
    void setIterationsCount(int value);
    void startHighQuality();
    bool hasResult() { return find<QToolButton>("btnSave")->isEnabled(); }
    QImage getShownImage();
    void acceptDialogs(const std::function<void(QDialog*)>& prepare = [](QDialog*) {});

    QTemporaryDir dir;
    QImage photo;
    QScopedPointer<MainWindow> window;
    QTimer dialogTimer;
    int messagesCount;
    QString oldDir;
    QVariant oldShowHelp, oldOpenExample;
};

static const int WIDTH = 240;
static const int HEIGHT = 160;

static QImage toRgb(const QImage& image) {
    return image.convertToFormat(QImage::Format_RGB32);
}

// Mean difference of all channels
static double getDifference(const QImage& first, const QImage& second) {
    QImage a = toRgb(first);
    QImage b = toRgb(second);
    if (a.size() != b.size()) {
        return 255;
    }
    double sum = 0;
    for (int y = 0; y < a.height(); y++) {
        for (int x = 0; x < a.width(); x++) {
            QRgb p = a.pixel(x, y);
            QRgb q = b.pixel(x, y);
            sum += std::abs(qRed(p) - qRed(q)) + std::abs(qGreen(p) - qGreen(q)) + std::abs(qBlue(p) - qBlue(q));
        }
    }
    return sum/(3.0*a.width()*a.height());
}

// QFileDialog::selectFile() is ignored when the edit field has focus, so fill the field like a user
static void typeFileName(QDialog* dialog, const QString& fileName) {
    dialog->findChild<QLineEdit*>("fileNameEdit")->setText(fileName);
}

static Blur* createBlur(ProcessMode mode) {
    GaussianBlur* blur = new GaussianBlur();
    blur->radius = 2;
    blur->smooth = 30;
    blur->mode = mode;
    return blur;
}

// JPEG with "rotate 90 CW" flag in EXIF, Qt can't write it
static QByteArray addExifRotation(const QByteArray& jpeg) {
    static const char exif[] =
        "\xFF\xE1\x00\x22" "Exif\0\0" "MM\0\x2A\0\0\0\x08" "\0\x01" "\x01\x12\0\x03\0\0\0\x01\0\x06\0\0" "\0\0\0\0";
    return jpeg.left(2) + QByteArray(exif, sizeof(exif) - 1) + jpeg.mid(2);
}

void AppTests::initTestCase() {
    QVERIFY(dir.isValid());
    // Application checks updates at startup, tests must not depend on network
    QNetworkProxy::setApplicationProxy(QNetworkProxy(QNetworkProxy::HttpProxy, "127.0.0.1", 1));

    QSettings settings("SmartDeblur", "SmartDeblur");
    oldShowHelp = settings.value("ShowHelpOnStartup");
    oldOpenExample = settings.value("OpenExampleAfterHelp");
    settings.setValue("ShowHelpOnStartup", false);
    settings.setValue("OpenExampleAfterHelp", true);
    settings.sync();

    // Left and right parts are different to detect any geometry problems
    photo = QImage(WIDTH, HEIGHT, QImage::Format_RGB32);
    for (int y = 0; y < HEIGHT; y++) {
        for (int x = 0; x < WIDTH; x++) {
            int value = 60 + 120*x/WIDTH + ((x/12 + y/16)%2)*40;
            photo.setPixel(x, y, qRgb(value, value*3/4 + 20, 230 - value));
        }
    }
    QVERIFY(photo.save(path("color.png")));
    QVERIFY(photo.scaled(180, 140).save(path("second.png")));
    QVERIFY(photo.convertToFormat(QImage::Format_Grayscale8).save(path("gray.jpg"), 0, 100));
    QVERIFY(photo.convertToFormat(QImage::Format_Indexed8).save(path("palette.png")));
    QVERIFY(photo.convertToFormat(QImage::Format_Mono).save(path("mono.png")));
    QVERIFY(photo.convertToFormat(QImage::Format_ARGB32).save(path("alpha.png")));
#if QT_VERSION >= QT_VERSION_CHECK(5, 12, 0)
    QVERIFY(photo.convertToFormat(QImage::Format_RGBA64).save(path("deep.png")));
#endif
    QVERIFY(photo.copy(0, 0, WIDTH - 1, HEIGHT - 1).save(path("odd.png")));
    QVERIFY(photo.copy(0, 0, 1, HEIGHT).save(path("onepixel.png")));

    QVERIFY(photo.save(path("plain.jpg"), 0, 100));
    QFile plain(path("plain.jpg"));
    QVERIFY(plain.open(QIODevice::ReadOnly));
    QFile rotated(path("rotated.jpg"));
    QVERIFY(rotated.open(QIODevice::WriteOnly));
    rotated.write(addExifRotation(plain.readAll()));

    QFile text(path("notes.txt"));
    QVERIFY(text.open(QIODevice::WriteOnly));
    text.write("not an image");

    oldDir = QDir::currentPath();
    QDir::setCurrent(dir.path());
}

void AppTests::init() {
    messagesCount = 0;
    acceptDialogs();
    dialogTimer.start(20);
    window.reset(new MainWindow());
    window->show();
}

void AppTests::cleanup() {
    window.reset();
    dialogTimer.stop();
}

void AppTests::cleanupTestCase() {
    QDir::setCurrent(oldDir);
    QSettings settings("SmartDeblur", "SmartDeblur");
    if (oldShowHelp.isValid()) {
        settings.setValue("ShowHelpOnStartup", oldShowHelp);
    } else {
        settings.remove("ShowHelpOnStartup");
    }
    if (oldOpenExample.isValid()) {
        settings.setValue("OpenExampleAfterHelp", oldOpenExample);
    } else {
        settings.remove("OpenExampleAfterHelp");
    }
}

// Modal dialogs block the test, so close them from the timer
void AppTests::acceptDialogs(const std::function<void(QDialog*)>& prepare) {
    dialogTimer.disconnect();
    connect(&dialogTimer, &QTimer::timeout, this, [this, prepare] {
        QDialog* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
        if (dialog) {
            if (qobject_cast<QMessageBox*>(dialog)) {
                messagesCount++;
            } else {
                prepare(dialog);
            }
            // Not directly from the timer: if accept() opens one more dialog, the timer must be able to close it too
            QMetaObject::invokeMethod(dialog, "accept", Qt::QueuedConnection);
        }
    });
}

void AppTests::drop(const QString& fileName) {
    QMimeData data;
    data.setUrls(QList<QUrl>() << QUrl::fromLocalFile(fileName));
    QDragEnterEvent enter(QPoint(10, 10), Qt::CopyAction, &data, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(window.data(), &enter);
    QDropEvent event(QPoint(10, 10), Qt::CopyAction, &data, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(window.data(), &event);
}

// Many iterations give enough time to do something during the processing
void AppTests::setIterationsCount(int value) {
    QSpinBox* spinBox = find<QSpinBox>("tvIterationsCountSpinBox");
    spinBox->setMaximum(value);
    spinBox->setValue(value);
}

void AppTests::startHighQuality() {
    setIterationsCount(5000);
    QMetaObject::invokeMethod(find<QSlider>("sliderRadius"), "sliderReleased");
    QTRY_VERIFY(window->findChild<QProgressBar*>()->format().contains("High-Quality"));
}

QImage AppTests::getShownImage() {
    QLabel* label = qobject_cast<QLabel*>(find<QScrollArea>("scrollArea")->widget());
#if QT_VERSION >= QT_VERSION_CHECK(5, 15, 0)
    return label->pixmap(Qt::ReturnByValue).toImage();
#else
    return label->pixmap() ? label->pixmap()->toImage() : QImage();
#endif
}

void AppTests::opensImagesOfAllFormats_data() {
    QTest::addColumn<QString>("fileName");
    QTest::newRow("color") << "color.png";
    QTest::newRow("grayscale jpeg") << "gray.jpg";
    QTest::newRow("palette") << "palette.png";
    QTest::newRow("1 bit") << "mono.png";
    QTest::newRow("alpha") << "alpha.png";
#if QT_VERSION >= QT_VERSION_CHECK(5, 12, 0)
    QTest::newRow("16 bits per channel") << "deep.png";
#endif
    QTest::newRow("odd size") << "odd.png";
}

// With the smallest radius the result must be almost the same as the source
void AppTests::opensImagesOfAllFormats() {
    QFETCH(QString, fileName);
    QImage expected = toRgb(QImage(path(fileName)));
    expected = expected.copy(0, 0, expected.width() & ~1, expected.height() & ~1);

    drop(path(fileName));
    QCOMPARE(getShownImage().size(), expected.size());
    QVERIFY(getDifference(getShownImage(), expected) < 0.01);

    find<QSlider>("sliderPSNR")->setValue(5);
    QTRY_VERIFY(hasResult());
    QTRY_VERIFY2(getDifference(getShownImage(), expected) < 2, "Result differs from the source");
}

void AppTests::respectsExifOrientation() {
#if QT_VERSION >= QT_VERSION_CHECK(5, 5, 0)
    drop(path("rotated.jpg"));
    QCOMPARE(getShownImage().size(), QSize(HEIGHT, WIDTH));
#else
    QSKIP("Not supported by this version of Qt");
#endif
}

void AppTests::keepsPhotoWhenNextFileIsBroken() {
    drop(path("color.png"));
    drop(path("notes.txt"));
    QCOMPARE(messagesCount, 1);
    QVERIFY(getDifference(getShownImage(), photo) < 0.01);
    setRadius(30);
    QTRY_VERIFY(hasResult());

    drop(path("second.png"));
    QCOMPARE(getShownImage().size(), QSize(180, 140));
    setRadius(20);
    QTRY_VERIFY(hasResult());
    QCOMPARE(getShownImage().size(), QSize(180, 140));
}

void AppTests::survivesSliderAfterBrokenFirstFile() {
    drop(path("notes.txt"));
    QCOMPARE(messagesCount, 1);
    setRadius(50);
    QTest::qWait(200);
    QVERIFY(!hasResult());
}

void AppTests::rejectsTooSmallImage() {
    drop(path("onepixel.png"));
    QCOMPARE(messagesCount, 1);
    setRadius(50);
    QTest::qWait(200);
    QVERIFY(!hasResult());
}

void AppTests::opensAnotherPhotoDuringHighQuality() {
    drop(path("color.png"));
    setRadius(40);
    startHighQuality();
    for (int i = 0; i < 5; i++) {
        drop(path(i%2 ? "color.png" : "second.png"));
        startHighQuality();
    }
    drop(path("second.png"));
    // Results of the previous photo must not appear
    QTest::qWait(300);
    QVERIFY(!hasResult());
    QCOMPARE(getShownImage().size(), QSize(180, 140));
}

// Result can be already in the event queue when the next photo is opened
void AppTests::ignoresResultOfPreviousPhoto() {
    drop(path("color.png"));
    setRadius(40);
    QThread::msleep(300);
    drop(path("second.png"));
    QTest::qWait(300);
    QVERIFY(!hasResult());
    QCOMPARE(getShownImage().size(), QSize(180, 140));
}

void AppTests::closesDuringHighQuality() {
    drop(path("color.png"));
    setRadius(40);
    startHighQuality();
    QElapsedTimer timer;
    timer.start();
    window.reset();
    QVERIFY2(timer.elapsed() < 5000, "Window waits for the end of processing");
}

// Channels are processed one by one, user must not see an image without some of them
void AppTests::neverShowsUnfinishedImage() {
    drop(path("color.png"));
    setRadius(20);
    QTRY_VERIFY(hasResult());
    // Wait for the color preview, it replaces the gray one
    QTRY_VERIFY(!getShownImage().isGrayscale());
    const QImage preview = getShownImage();

    setIterationsCount(300);
    QToolButton* showOriginal = find<QToolButton>("btnShowOriginal");
    QProgressBar* progress = window->findChild<QProgressBar*>();
    QMetaObject::invokeMethod(find<QSlider>("sliderRadius"), "sliderReleased");
    QTRY_VERIFY(progress->value() >= 45 && progress->format().contains("High-Quality"));
    // Red channel is ready at this moment
    showOriginal->click();
    QVERIFY(getDifference(getShownImage(), preview) < 0.01);
}

void AppTests::neverSendsCanceledImage() {
    const QImage image = toRgb(photo);
    WorkerThread worker;
    worker.getDeconvolutionTool()->setTVIterationsCount(300);
    std::atomic<int> progress(0);
    std::atomic<int> resultsCount(0);
    std::atomic<int> brokenCount(0);
    connect(worker.getDeconvolutionTool(), &DeconvolutionTool::progressEvent, &worker, [&](int value, QString) { progress = value; }, Qt::DirectConnection);
    connect(&worker, &WorkerThread::deconvolutionFinished, &worker, [&](QImage result, int, int) {
        const QRgb pixel = result.pixel(WIDTH/2, HEIGHT/2);
        if (qGreen(pixel) == 0 || qBlue(pixel) == 0) {
            brokenCount++;
        }
        resultsCount++;
    }, Qt::DirectConnection);
    worker.initFFT(image);
    worker.start();

    worker.deconvolutionRequest(image, createBlur(HIGH_QUALITY), 1);
    // Red channel is ready at this moment
    QTRY_VERIFY(progress >= 45);
    worker.deconvolutionRequest(image, createBlur(PREVIEW_GRAY), 2);
    // Gray and color previews
    QTRY_VERIFY(resultsCount >= 2);
    QCOMPARE(int(brokenCount), 0);
    QCOMPARE(int(resultsCount), 2);
}

void AppTests::allowsSaveOnlyWithResult() {
    QVERIFY(!hasResult());
    drop(path("color.png"));
    QVERIFY(!hasResult());
    setRadius(20);
    QTRY_VERIFY(hasResult());
    drop(path("second.png"));
    QVERIFY(!hasResult());
}

void AppTests::addsExtensionWhenSaving() {
    drop(path("color.png"));
    setRadius(20);
    QTRY_VERIFY(hasResult());
    QTRY_VERIFY(!getShownImage().isGrayscale());

    acceptDialogs([](QDialog* dialog) { typeFileName(dialog, "restored"); });
    find<QToolButton>("btnSave")->click();
    QCOMPARE(messagesCount, 0);
    QVERIFY(QFile::exists(path("restored.png")));
    QVERIFY(getDifference(QImage(path("restored.png")), getShownImage()) < 0.01);
}

void AppTests::reportsFailedSave() {
    drop(path("color.png"));
    setRadius(20);
    QTRY_VERIFY(hasResult());

    acceptDialogs([](QDialog* dialog) { typeFileName(dialog, "restored.unknown"); });
    find<QToolButton>("btnSave")->click();
    QCOMPARE(messagesCount, 1);
}

void AppTests::keepsPhotoWhenHelpCloses() {
    drop(path("color.png"));
    find<QToolButton>("btnAbout")->click();
    QCOMPARE(getShownImage().size(), QSize(WIDTH, HEIGHT));
}

void AppTests::opensExampleFromHelpWhenNothingIsOpen() {
    find<QToolButton>("btnAbout")->click();
    QVERIFY(!getShownImage().isNull());
}

void AppTests::keepsViewCenterWhenZooming() {
    QVERIFY(photo.scaled(3000, 2200).save(path("big.png")));
    drop(path("big.png"));
    QScrollArea* area = find<QScrollArea>("scrollArea");
    QScrollBar* scroll = area->horizontalScrollBar();
    auto getCenter = [&] { return (scroll->value() + area->viewport()->width()/2.0)*3000/area->widget()->width(); };

    find<QToolButton>("btnZoomNormal")->click();
    find<QToolButton>("btnZoomOut")->click();
    QCoreApplication::processEvents();
    scroll->setValue(scroll->maximum()*2/3);
    const double center = getCenter();
    find<QToolButton>("btnZoomIn")->click();
    QCoreApplication::processEvents();
    QVERIFY2(std::fabs(getCenter() - center) < 30, qPrintable(QString("%1 -> %2").arg(center).arg(getCenter())));

    find<QToolButton>("btnZoomOut")->click();
    QCoreApplication::processEvents();
    find<QToolButton>("btnZoomNormal")->click();
    QCoreApplication::processEvents();
    QVERIFY2(std::fabs(getCenter() - center) < 30, qPrintable(QString("%1 -> %2").arg(center).arg(getCenter())));
}

void AppTests::showsRealInitialValues() {
    QCOMPARE(find<QLabel>("labelStrength")->text(), QString("0%"));
    find<QSlider>("sliderMotionAngle")->setValue(33);
    QCOMPARE(find<QLabel>("labelMotionAngle")->text(), QString("33") + QChar(0x00B0));
}

void AppTests::convertsImageToMatrixAndBack() {
    const bool modes[] = { false, true };
    const CurrentChannel channels[] = { RED, GREEN, BLUE };
    for (bool isLinearLight : modes) {
        QImage result(photo.size(), QImage::Format_RGB32);
        for (CurrentChannel channel : channels) {
            std::vector<double> matrix;
            ImageUtils::fillMatrixFromImage(matrix, photo, channel, isLinearLight);
            ImageUtils::fillImageFromMatrix(result, matrix, channel, isLinearLight);
        }
        QCOMPARE(result, photo);
    }
}

void AppTests::appliesLinearLightSetting() {
    drop(path("color.png"));
    setRadius(20);
    QTRY_VERIFY(hasResult() && !getShownImage().isGrayscale());
    const QImage usual = getShownImage();

    QCheckBox* checkBox = find<QCheckBox>("linearLightCheckBox");
    QVERIFY(!checkBox->isChecked());
    checkBox->setChecked(true);
    QTRY_VERIFY(!getShownImage().isGrayscale() && getDifference(getShownImage(), usual) > 1);
    checkBox->setChecked(false);
    QTRY_VERIFY(getDifference(getShownImage(), usual) < 0.01);
}

// Request that comes right after the end of the previous one must not be lost
void AppTests::processesLastOfFrequentRequests() {
    const QImage image = toRgb(photo).copy(0, 0, 32, 32);
    WorkerThread worker;
    worker.getDeconvolutionTool()->setTVIterationsCount(1);
    std::atomic<int> lastId(-1);
    connect(&worker, &WorkerThread::deconvolutionFinished, &worker, [&](QImage, int, int id) { lastId = id; }, Qt::DirectConnection);
    worker.initFFT(image);
    worker.start();

    auto request = [&](int id) { worker.deconvolutionRequest(image, createBlur(HIGH_QUALITY), id); };
    auto waitFor = [&](int id) {
        QElapsedTimer timer;
        timer.start();
        while (lastId != id && timer.elapsed() < 5000) {
            QThread::yieldCurrentThread();
        }
        return lastId == id;
    };
    for (int i = 0; i < 3000; i++) {
        request(2*i);
        QVERIFY(waitFor(2*i));
        request(2*i + 1);
        QVERIFY2(waitFor(2*i + 1), qPrintable(QString("Request %1 is lost").arg(i)));
    }
}

QTEST_MAIN(AppTests)
#include "AppTests.moc"
