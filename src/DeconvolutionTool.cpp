#include "DeconvolutionTool.h"

#include <memory>
#include <QDebug>
#include <QThread>

static int getIdealThreadsCount() {
#ifndef HAVE_CUFFT
    return QThread::idealThreadCount() > 0 ? QThread::idealThreadCount() : 2;
#else
    return 1;
#endif
}

DeconvolutionTool::DeconvolutionTool(QObject* parent) :
    QObject(parent),
    isProcessingCancelled(false),
    tvIterationsCount(500),
    previewMethod(0),
    isLinearLight(false),
    threadsCount(getIdealThreadsCount()),
    deconvolver(threadsCount) {
    qDebug("Init Multi-Threading with threads count: %d", threadsCount);
}

void DeconvolutionTool::initFFT(const QImage &inputImage) {
    deconvolver.setImageSize(inputImage.width(), inputImage.height());
}

bool DeconvolutionTool::doDeconvolution(const QImage &inputImage, QImage &outputImage, const Blur &blur) {
    std::unique_ptr<Solver> solver;
    if (blur.mode == HIGH_QUALITY) {
        solver.reset(new TotalVariationSolver(tvIterationsCount));
    } else if (previewMethod == 0) {
        solver.reset(new WienerSolver());
    } else {
        solver.reset(new TikhonovSolver());
    }

    deconvolver.setKernel(blur.buildKernel());
    // All channels must be processed in the same way, even if the setting is changed at this moment
    const bool isLinear = isLinearLight;

    if (blur.mode == PREVIEW_GRAY) {
        // Gray preview is fast and always finished, even if it is already canceled by the next request
        doDeconvolutionForChannel(inputImage, outputImage, blur, *solver, isLinear, GRAY, 0, 100, "Preview");
        return !isProcessingCancelled;
    }

    const QString progressText = blur.mode == PREVIEW_COLOR ? "Color Preview" : "High-Quality";
    return doDeconvolutionForChannel(inputImage, outputImage, blur, *solver, isLinear, RED, 10, 40, progressText)
            && doDeconvolutionForChannel(inputImage, outputImage, blur, *solver, isLinear, GREEN, 40, 70, progressText)
            && doDeconvolutionForChannel(inputImage, outputImage, blur, *solver, isLinear, BLUE, 70, 100, progressText);
}

bool DeconvolutionTool::doDeconvolutionForChannel(const QImage &inputImage, QImage &outputImage, const Blur &blur, const Solver &solver, bool isLinear,
                                                  CurrentChannel channel, int beginProgress, int endProgress, const QString &progressText) {
    const bool isCancelable = blur.mode != PREVIEW_GRAY;
    if (isCancelable) {
        if (isProcessingCancelled) {
            return false;
        }
        emit progressEvent(beginProgress, progressText);
    }

    ImageUtils::fillMatrixFromImage(channelMatrix, inputImage, channel, isLinear);
    bool isCompleted = deconvolver.restore(channelMatrix, solver, blur.smooth, blur.radius,
        [&](int percent) { emit progressEvent(beginProgress + percent*(endProgress - beginProgress)/100, progressText); },
        [&] { return isCancelable && isProcessingCancelled; });
    if (isCompleted) {
        ImageUtils::fillImageFromMatrix(outputImage, channelMatrix, channel, isLinear);
    }
    return isCompleted && !(isCancelable && isProcessingCancelled);
}

int DeconvolutionTool::getThreadsCount() {
    return threadsCount;
}

void DeconvolutionTool::cancelProcessing() {
    isProcessingCancelled = true;
}

void DeconvolutionTool::resetCancellation() {
    isProcessingCancelled = false;
}

void DeconvolutionTool::setTVIterationsCount(int value) {
    tvIterationsCount = value;
}

void DeconvolutionTool::setPreviewMethod(int value) {
    previewMethod = value;
}

void DeconvolutionTool::setLinearLight(bool value) {
    isLinearLight = value;
}
