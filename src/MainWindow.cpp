#include "MainWindow.h"

#include <QMimeData>
#include <QImageReader>
#include "ui_MainWindow.h"


const double MainWindow::MAX_IMAGE_PIXELS = 3000000;
double MainWindow::MAX_IMAGE_DIMENSION = 3000;
const int MainWindow::SAVE_QUALITY = 95;
const QString MainWindow::appVersion = "1.28";

MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent), ui(new Ui::MainWindow) {


    ui->setupUi(this);

    setWindowTitle("SmartDeblur v. " + appVersion);
    resize(1000, 700);

    helpDialog = new HelpDialog(this);

    imageLabel = new QLabel;
    imageLabel->setBackgroundRole(QPalette::Base);
    imageLabel->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Ignored);
    imageLabel->setScaledContents(true);

    ui->scrollArea->setBackgroundRole(QPalette::Dark);
    ui->scrollArea->setWidget(imageLabel);

    radius = 9;
    quality = 30;
    feather = 20;
    strength = 0;
    motionLength = 0.1;
    motionAngle = 0;
    scaleFactor = 1;
    imageId = 0;

    workerThread = new WorkerThread();

    createActions();
    initControls();
    updateZoomControls();

    progressBar = new QProgressBar();
    progressBar->setStyleSheet("QProgressBar { border: 2px solid grey;  border-radius: 5px; text-align: center; }");
    progressBar->setValue(0);
    progressBar->setVisible(false);
    lblDeconvolutionTime = new QLabel();
    lblThreadsCount = new QLabel();
    lblImageSize = new QLabel();
    ui->statusBar->addWidget(lblThreadsCount);
    ui->statusBar->addWidget(lblImageSize);
    ui->statusBar->addWidget(lblDeconvolutionTime);
    ui->statusBar->addWidget(progressBar);

    workerThread->start();

    if (helpDialog->isShowOnStartup()) {
        // Delay start because we need to wait while main window will be initialized
        startupTimer = new QTimer();
        startupTimer->setSingleShot(true);
        connect(startupTimer, SIGNAL(timeout()), SLOT(help()));
        startupTimer->start(500);
    }

    checkUpdatesThread = new CheckUpdatesThread();
    //checkUpdatesThread->start();
}


MainWindow::~MainWindow() {
    delete workerThread; // cancels and joins
    delete ui;
}

void MainWindow::updatePreviewImage(QImage result, int deconvolutionTime, int resultImageId) {
    // Ignore results of the previously opened image
    if (resultImageId != imageId) {
        return;
    }
    outputImage = result;
    ui->btnSave->setEnabled(true);
    ui->btnShowOriginal->setEnabled(true);
    progressBar->setValue(0);
    progressBar->setVisible(false);
    // Hack to force update resized pixmap
    imageLabel->setPixmap(QPixmap::fromImage(outputImage));

    lblDeconvolutionTime->setText(" Last operation time: " + QString::number(deconvolutionTime) + " ms ");
}

void MainWindow::updateProgress(int value, QString text) {
    progressBar->setFormat(QString("%1: %p%").arg(text));
    progressBar->setVisible(true);
    progressBar->setValue(value);
    if (value==progressBar->maximum()) {
        progressBar->setVisible(false);
    }

}

Blur *MainWindow::generateBlurInfo(bool previewMode) {
    Blur* blur;
    if (ui->comboBoxType->currentIndex() == 1) {
        MotionBlur* motionBlur = new MotionBlur();
        motionBlur->radius = motionLength;
        motionBlur->angle = motionAngle;
        blur = motionBlur;
    } else if (ui->comboBoxType->currentIndex() == 2) {
        GaussianBlur* gaussianBlur = new GaussianBlur();
        gaussianBlur->radius = radius;
        blur = gaussianBlur;
    } else {
        FocusBlur* focusBlur = new FocusBlur();
        focusBlur->radius = radius;
        focusBlur->edgeFeather = feather;
        focusBlur->correctionStrength = strength;
        blur = focusBlur;
    }

    blur->smooth = quality;
    blur->mode = previewMode ? PREVIEW_GRAY : HIGH_QUALITY;
    // Update kernel preview
    QImage kernelImage = ImageUtils::buildKernelImage(blur->buildKernel());
    ui->labelKernelPreview->setPixmap(QPixmap::fromImage(kernelImage.scaled(ui->labelKernelPreview->size())));

    return blur;
}


void MainWindow::updatePreviewDeconvolution() {
    requestDeconvolution(true);
}


void MainWindow::updateFullDeconvolution() {
    requestDeconvolution(false);
}

void MainWindow::requestDeconvolution(bool previewMode) {
    Blur* blur = generateBlurInfo(previewMode);
    if (inputImage.isNull()) {
        delete blur;
        return;
    }
    workerThread->deconvolutionRequest(inputImage, blur, imageId);
}

void MainWindow::radiusChanged() {
    radius = ui->sliderRadius->value()/10.0;
    ui->labelRadius->setText(QString::number(radius));
    updatePreviewDeconvolution();

}

void MainWindow::PSNRChanged() {
    // Non-linear transformation
    quality = ui->sliderPSNR->value();
    ui->labelPSNR->setText(QString::number(quality) + "%");
    updatePreviewDeconvolution();
}

void MainWindow::kernelFeatherChanged() {
    feather = ui->sliderKernelFeather->value();
    ui->labelFeather->setText(QString::number(feather) + "%");
    updatePreviewDeconvolution();;
}

void MainWindow::kernelStrengthChanged() {
    strength = ui->sliderKernelStrength->value();
    ui->labelStrength->setText(QString::number(strength) + "%");
    updatePreviewDeconvolution();;
}

void MainWindow::motionLengthChanged() {
    motionLength = ui->sliderMotionLength->value()/10.0;
    ui->labelMotionLength->setText(QString::number(motionLength));
    updatePreviewDeconvolution();

}

void MainWindow::motionAngleChanged() {
    motionAngle = ui->sliderMotionAngle->value();
    ui->labelMotionAngle->setText(QString::number(motionAngle) + QChar(0x00B0));
    updatePreviewDeconvolution();
}

void MainWindow::defectTypeChanged(int type) {
    bool motionVisible = type == 1;
    int yMotion1 = 29;
    int yMotion2 = 49;
    int yMotion3 = 69;

    bool focusVisible = type == 0;
    int yFocus1 = 36;
    int yFocus2 = 63;

    bool gaussianVisible = type == 2;

    // Set visibility
    ui->labelMotionLengthCaption->setVisible(motionVisible);
    ui->labelMotionLength->setVisible(motionVisible);
    ui->sliderMotionLength->setVisible(motionVisible);

    ui->labelMotionAngleCaption->setVisible(motionVisible);
    ui->labelMotionAngle->setVisible(motionVisible);
    ui->sliderMotionAngle->setVisible(motionVisible);

    ui->labelRadiusCaption->setVisible(focusVisible || gaussianVisible);
    ui->labelRadius->setVisible(focusVisible || gaussianVisible);
    ui->sliderRadius->setVisible(focusVisible || gaussianVisible);

    ui->labelFeatherCaption->setVisible(focusVisible);
    ui->labelFeather->setVisible(focusVisible);
    ui->sliderKernelFeather->setVisible(focusVisible);

    ui->labelStrengthCaption->setVisible(focusVisible);
    ui->labelStrength->setVisible(focusVisible);
    ui->sliderKernelStrength->setVisible(focusVisible);

    // Move controls
    if (type == 1) {
        // Out of Focus Blur
        ui->labelMotionLengthCaption->move( ui->labelMotionLengthCaption->x(), yMotion1);
        ui->labelMotionLength->move( ui->labelMotionLength->x(), yMotion1);
        ui->sliderMotionLength->move( ui->sliderMotionLength->x(), yMotion1);

        ui->labelMotionAngleCaption->move( ui->labelMotionAngleCaption->x(), yMotion2);
        ui->labelMotionAngle->move( ui->labelMotionAngle->x(), yMotion2);
        ui->sliderMotionAngle->move( ui->sliderMotionAngle->x(), yMotion2);

        ui->labelPSNRCaption->move( ui->labelPSNRCaption->x(), yMotion3);
        ui->labelPSNR->move( ui->labelPSNR->x(), yMotion3);
        ui->sliderPSNR->move( ui->sliderPSNR->x(), yMotion3);
    } else {
        // Motion Blur
        ui->labelRadiusCaption->move( ui->labelRadiusCaption->x(), yFocus1);
        ui->labelRadius->move( ui->labelRadius->x(), yFocus1);
        ui->sliderRadius->move( ui->sliderRadius->x(), yFocus1);

        ui->labelPSNRCaption->move( ui->labelPSNRCaption->x(), yFocus2);
        ui->labelPSNR->move( ui->labelPSNR->x(), yFocus2);
        ui->sliderPSNR->move( ui->sliderPSNR->x(), yFocus2);
    }

    updateFullDeconvolution();
}

void MainWindow::dragEnterEvent(QDragEnterEvent *event)
{
    event->acceptProposedAction();
}

void MainWindow::dragMoveEvent(QDragMoveEvent *event)
{
    event->acceptProposedAction();
}


void MainWindow::dropEvent(QDropEvent *event)
{
    QList<QUrl> urls = event->mimeData()->urls();
    if (urls.isEmpty()) {
        return;
    }

    QString fileName = urls.first().toLocalFile();
    if (fileName.isEmpty()) {
        return;
    }
    event->acceptProposedAction();
    openFile(fileName);

}

void MainWindow::openFile(QString fileName) {
    QImageReader reader(fileName);
#if QT_VERSION >= QT_VERSION_CHECK(5, 5, 0)
    reader.setAutoTransform(true); // respect EXIF orientation
#endif
    QImage image = reader.read();
    // Load into a local first: if it fails, the current image stays intact
    if (image.isNull() || image.width() < 2 || image.height() < 2) {
        QMessageBox::information(this, tr("Smart Deblur"),
                                 tr("Cannot load %1.").arg(fileName));
        return;
    }

    // Resize image if it's necessary
    bool isResized = image.width() > MAX_IMAGE_DIMENSION || image.height() > MAX_IMAGE_DIMENSION;
    if (isResized) {
        image = image.scaled(MAX_IMAGE_DIMENSION, MAX_IMAGE_DIMENSION, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    }

    // Engine needs even sizes and reads pixels as QRgb, so grayscale/indexed/16-bit images must be converted
    image = image.copy(0, 0, qMax(2, image.width() & ~1), qMax(2, image.height() & ~1)).convertToFormat(QImage::Format_RGB32);

    // Waits for the worker, so buffers are not freed while they are in use
    int threadsCount = workerThread->initFFT(image);
    inputImage = image;
    outputImage = QImage();
    imageId++;

    lblThreadsCount->setText(tr(" Threads: %1 ").arg(threadsCount));
    lblImageSize->setText(tr(" Image Size: %1 x %2 ").arg(inputImage.width()).arg(inputImage.height()));
    // Enabled again when the first result arrives
    ui->btnSave->setEnabled(false);
    ui->btnShowOriginal->setEnabled(false);

    imageLabel->setPixmap(QPixmap::fromImage(inputImage));
    ui->checkBoxFitToWindow->setChecked(true);
    fitToWindow();

    if (isResized) {
        QMessageBox::information(this, tr("Smart Deblur"),
                                 tr("Image was resized to %1 * %2 for performance reasons")
                                 .arg(inputImage.width()).arg(inputImage.height()));
    }
}

void MainWindow::open() {
    QString fileName = QFileDialog::getOpenFileName(this,
                                                    tr("Open File"), QDir::currentPath());
    if (!fileName.isEmpty()) {
        openFile(fileName);
    }
}

void MainWindow::save() {
    QFileDialog dialog(this, tr("Save File"), QDir::currentPath(), tr("Images (*.png *.jpg)"));
    dialog.setAcceptMode(QFileDialog::AcceptSave);
    // Without extension QImage can't choose a format and saves nothing.
    // Let the dialog add it, so it also asks before overwriting
    dialog.setDefaultSuffix("png");
    if (dialog.exec() != QDialog::Accepted || dialog.selectedFiles().isEmpty()) {
        return;
    }

    QString fileName = dialog.selectedFiles().first();
    if (!outputImage.save(fileName, 0, SAVE_QUALITY)) {
        QMessageBox::warning(this, tr("Smart Deblur"),
                             tr("Cannot save %1.").arg(fileName));
    }
}

void MainWindow::zoomIn() {
    ui->checkBoxFitToWindow->setChecked(false);
    scaleImage(scaleFactor*2.0);
}

void MainWindow::zoomOut() {
    ui->checkBoxFitToWindow->setChecked(false);
    scaleImage(scaleFactor*0.5);
}

void MainWindow::actualSize() {
    ui->checkBoxFitToWindow->setChecked(false);
    scaleImage(1);
}

void MainWindow::fitToWindow() {
    if (inputImage.isNull()) {
        return;
    }

    double factor = qMin(
                ui->scrollArea->width()/((double)inputImage.width()),
                ui->scrollArea->height()/((double)inputImage.height()));
    if (factor > 1) {
        factor = 1;
    }
    scaleImage(factor);
}

void MainWindow::help() {
    helpDialog->exec();
    // Never replace an image the user is working on
    if (inputImage.isNull() && helpDialog->isOpenExampleAfterClose()) {
        openFile(":/SmartDeblur/Icons/BlurExample1.jpg");
    }
}

void MainWindow::showOriginalPressed() {
    imageLabel->setPixmap(QPixmap::fromImage(inputImage));
}

void MainWindow::showOriginalReleased() {
    imageLabel->setPixmap(QPixmap::fromImage(outputImage));
}


void MainWindow::scaleImage(double factor) {
    if (inputImage.isNull()) {
        return;
    }

    // To keep the view center, scroll bars need a relative change and their values before the resize
    double relativeFactor = factor / scaleFactor;
    int horizontalValue = ui->scrollArea->horizontalScrollBar()->value();
    int verticalValue = ui->scrollArea->verticalScrollBar()->value();

    scaleFactor = factor;
    imageLabel->resize(scaleFactor * inputImage.size());

    adjustScrollBar(ui->scrollArea->horizontalScrollBar(), horizontalValue, relativeFactor);
    adjustScrollBar(ui->scrollArea->verticalScrollBar(), verticalValue, relativeFactor);

    ui->btnZoomIn->setEnabled(scaleFactor < 1.0);
    ui->btnZoomOut->setEnabled(scaleFactor > 0.3);
}

void MainWindow::initControls() {
    ui->sliderRadius->setValue(1);
    ui->sliderPSNR->setValue(29);
    ui->sliderKernelStrength->setValue(0);
    ui->sliderKernelFeather->setValue(20);

    ui->sliderMotionLength->setValue(1);
    ui->sliderMotionAngle->setValue(0);

    // setValue() doesn't emit valueChanged() if the value is the same, so sync explicitly
    kernelStrengthChanged();
    motionAngleChanged();

    ui->comboBoxType->setCurrentIndex(0);
    defectTypeChanged(0);

    ui->btnSave->setEnabled(false);
    ui->btnShowOriginal->setEnabled(false);

    ui->imageSizeLimitSpinBox->setValue(MAX_IMAGE_DIMENSION);

    this->setAcceptDrops(true);
}

void MainWindow::createActions() {
    connect(ui->btnZoomIn, SIGNAL(clicked()), this, SLOT(zoomIn()));
    connect(ui->btnZoomOut, SIGNAL(clicked()), this, SLOT(zoomOut()));
    connect(ui->btnZoomNormal, SIGNAL(clicked()), this, SLOT(actualSize()));
    connect(ui->checkBoxFitToWindow, SIGNAL(stateChanged(int)), SLOT(updateZoomControls()));

    connect(ui->btnOpen, SIGNAL(clicked()), this, SLOT(open()));
    connect(ui->btnSave, SIGNAL(clicked()), this, SLOT(save()));
    connect(ui->btnAbout, SIGNAL(clicked()), this, SLOT(help()));

    connect(ui->sliderRadius, SIGNAL(valueChanged(int)), this, SLOT(radiusChanged()));
    connect(ui->sliderKernelFeather, SIGNAL(valueChanged(int)), this, SLOT(kernelFeatherChanged()));
    connect(ui->sliderKernelStrength, SIGNAL(valueChanged(int)), this, SLOT(kernelStrengthChanged()));
    connect(ui->sliderMotionLength, SIGNAL(valueChanged(int)), this, SLOT(motionLengthChanged()));
    connect(ui->sliderMotionAngle, SIGNAL(valueChanged(int)), this, SLOT(motionAngleChanged()));
    connect(ui->sliderPSNR, SIGNAL(valueChanged(int)), this, SLOT(PSNRChanged()));

    connect(ui->sliderRadius, SIGNAL(sliderReleased()), this, SLOT(updateFullDeconvolution()));
    connect(ui->sliderKernelFeather, SIGNAL(sliderReleased()), this, SLOT(updateFullDeconvolution()));
    connect(ui->sliderKernelStrength, SIGNAL(sliderReleased()), this, SLOT(updateFullDeconvolution()));
    connect(ui->sliderPSNR, SIGNAL(sliderReleased()), this, SLOT(updateFullDeconvolution()));
    connect(ui->sliderMotionLength, SIGNAL(sliderReleased()), this, SLOT(updateFullDeconvolution()));
    connect(ui->sliderMotionAngle, SIGNAL(sliderReleased()), this, SLOT(updateFullDeconvolution()));

    connect(ui->btnShowOriginal, SIGNAL(pressed()), this, SLOT(showOriginalPressed()));
    connect(ui->btnShowOriginal, SIGNAL(released()), this, SLOT(showOriginalReleased()));

    connect(ui->comboBoxType, SIGNAL(currentIndexChanged(int)), this, SLOT(defectTypeChanged(int)));
    //connect(ui->, SIGNAL())

    connect(workerThread, SIGNAL(deconvolutionFinished(QImage,int,int)), SLOT(updatePreviewImage(QImage,int,int)));
    connect(workerThread->getDeconvolutionTool(), SIGNAL(progressEvent(int, QString)), this, SLOT(updateProgress(int, QString)));

    connect(ui->imageSizeLimitSpinBox, SIGNAL(valueChanged(int)), SLOT(imageSizeLimitChanged(int)));
    connect(ui->tvIterationsCountSpinBox, SIGNAL(valueChanged(int)), SLOT(tvIterationsCountChanged(int)));
    connect(ui->previewMethodComboBox, SIGNAL(currentIndexChanged(int)), SLOT(previewMethodChanged(int)));
    connect(ui->linearLightCheckBox, SIGNAL(toggled(bool)), SLOT(linearLightChanged(bool)));
}

void MainWindow::adjustScrollBar(QScrollBar *scrollBar, int oldValue, double factor) {
    scrollBar->setValue(int(factor * oldValue
                            + ((factor - 1) * scrollBar->pageStep()/2)));
}

void MainWindow::resizeEvent(QResizeEvent *resizeEvent) {
    if (ui->checkBoxFitToWindow->isChecked()) {
        fitToWindow();
    }
}

void MainWindow::updateZoomControls() {
    bool fitChecked = ui->checkBoxFitToWindow->isChecked();

    ui->scrollArea->setVerticalScrollBarPolicy(!fitChecked ? Qt::ScrollBarAsNeeded : Qt::ScrollBarAlwaysOff);
    ui->scrollArea->setHorizontalScrollBarPolicy(!fitChecked ? Qt::ScrollBarAsNeeded : Qt::ScrollBarAlwaysOff);

    if (fitChecked) {
        fitToWindow();
    }
}


void MainWindow::imageSizeLimitChanged(int value) {
    MAX_IMAGE_DIMENSION = value;
}

void MainWindow::tvIterationsCountChanged(int value) {
    workerThread->getDeconvolutionTool()->setTVIterationsCount(value);
}

void MainWindow::previewMethodChanged(int value) {
    workerThread->getDeconvolutionTool()->setPreviewMethod(value);
}

void MainWindow::linearLightChanged(bool value) {
    workerThread->getDeconvolutionTool()->setLinearLight(value);
    updatePreviewDeconvolution();
}
