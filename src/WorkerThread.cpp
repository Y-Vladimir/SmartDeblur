#include "WorkerThread.h"

#include <QElapsedTimer>
#include <QMutexLocker>

WorkerThread::WorkerThread(QObject *parent)
    : QThread(parent), hasRequest(false), isBusy(false), isStopping(false) {
    deconvolutionTool = new DeconvolutionTool();
}

WorkerThread::~WorkerThread() {
    {
        QMutexLocker locker(&mutex);
        isStopping = true;
        deconvolutionTool->cancelProcessing();
        requestCondition.wakeAll();
    }
    wait();
    delete deconvolutionTool;
}

void WorkerThread::cancelAndWait() {
    QMutexLocker locker(&mutex);
    hasRequest = false;
    deconvolutionTool->cancelProcessing();
    while (isBusy) {
        idleCondition.wait(&mutex);
    }
}

int WorkerThread::initFFT(const QImage &inputImage) {
    cancelAndWait();
    deconvolutionTool->initFFT(inputImage);
    return deconvolutionTool->getThreadsCount();
}

void WorkerThread::deconvolutionRequest(const QImage &inputImage, Blur *blur, int imageId) {
    QMutexLocker locker(&mutex);
    pendingRequest.inputImage = inputImage;
    pendingRequest.blur = QSharedPointer<Blur>(blur);
    pendingRequest.imageId = imageId;
    hasRequest = true;
    deconvolutionTool->cancelProcessing();
    requestCondition.wakeAll();
}

DeconvolutionTool *WorkerThread::getDeconvolutionTool() {
    return deconvolutionTool;
}

void WorkerThread::run() {
    while (true) {
        Request request;
        {
            QMutexLocker locker(&mutex);
            isBusy = false;
            idleCondition.wakeAll();
            while (!hasRequest && !isStopping) {
                requestCondition.wait(&mutex);
            }
            if (isStopping) {
                return;
            }
            request = pendingRequest;
            hasRequest = false;
            isBusy = true;
            // Reset together with taking the request, so a later cancel can't be overwritten
            deconvolutionTool->resetCancellation();
        }
        process(request);
    }
}

void WorkerThread::process(const Request &request) {
    QElapsedTimer timer;
    timer.start();
    QImage output(request.inputImage.size(), QImage::Format_RGB32);
    Blur& blur = *request.blur;

    bool isGrayPreview = blur.mode == PREVIEW_GRAY;
    bool isCompleted = deconvolutionTool->doDeconvolution(request.inputImage, output, blur);
    // Gray preview is always finished, even if a newer request has arrived
    if (isCompleted || isGrayPreview) {
        emit deconvolutionFinished(output, timer.elapsed(), request.imageId);
    }
    // If gray preview is not canceled, start color preview
    if (isCompleted && isGrayPreview) {
        blur.mode = PREVIEW_COLOR;
        if (deconvolutionTool->doDeconvolution(request.inputImage, output, blur)) {
            emit deconvolutionFinished(output, timer.elapsed(), request.imageId);
        }
    }
}
