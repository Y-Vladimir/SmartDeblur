#ifndef DECONVOLUTIONTHREAD_H
#define DECONVOLUTIONTHREAD_H

#include <atomic>
#include <QImage>
#include <QObject>
#include <QString>

#include "ImageUtils.h"
#include "Models/Blur.h"
#include "engine/Deconvolver.h"

// Connects the deconvolution engine with Qt: converts images and reports progress by signals
class DeconvolutionTool : public QObject
{
    Q_OBJECT

public:
    DeconvolutionTool(QObject* parent = 0);
    void initFFT(const QImage &inputImage);
    // Images must have 32-bit format and the same size as in initFFT.
    // Returns false if processing was canceled
    bool doDeconvolution(const QImage &inputImage, QImage &outputImage, const Blur &blur);
    int getThreadsCount();

    // These methods can be called from any thread
    void cancelProcessing();
    void resetCancellation();
    void setTVIterationsCount(int value);
    void setPreviewMethod(int value);
    void setLinearLight(bool value);

signals:
    void progressEvent(int, QString);

private:
    bool doDeconvolutionForChannel(const QImage &inputImage, QImage &outputImage, const Blur &blur, const Solver &solver, bool isLinear,
                                   CurrentChannel channel, int beginProgress, int endProgress, const QString &progressText);

    std::atomic<bool> isProcessingCancelled;
    std::atomic<int> tvIterationsCount;
    std::atomic<int> previewMethod;
    std::atomic<bool> isLinearLight;

    int threadsCount;
    Deconvolver deconvolver;
    std::vector<double> channelMatrix;
};



#endif // DECONVOLUTIONTHREAD_H
