#ifndef WORKERTHREAD_H
#define WORKERTHREAD_H

#include <QThread>
#include <QDebug>
#include <QWaitCondition>
#include <QMutex>
#include <QSharedPointer>
#include "DeconvolutionTool.h"

class WorkerThread : public QThread
{
    Q_OBJECT

public:
    explicit WorkerThread(QObject *parent = 0);
    ~WorkerThread();
    // Cancels current work, waits until the worker is idle, then (re)creates the FFT buffers
    int initFFT(const QImage &inputImage);
    // Takes ownership of blur
    void deconvolutionRequest(const QImage &inputImage, Blur *blur, int imageId);
    DeconvolutionTool* getDeconvolutionTool();

protected:
    void run();

private:
    struct Request {
        QImage inputImage;
        QSharedPointer<Blur> blur;
        int imageId;
    };
    void process(const Request &request);
    void cancelAndWait();

    // Everything below is guarded by the mutex
    QMutex mutex;
    QWaitCondition requestCondition;
    QWaitCondition idleCondition;
    Request pendingRequest;
    bool hasRequest;
    bool isBusy;
    bool isStopping;

    DeconvolutionTool *deconvolutionTool;

signals:
    // Result is passed by value: QImage is implicitly shared, so GUI never sees a half-written image
    void deconvolutionFinished(QImage result, int elapsedMs, int imageId);
};

#endif // WORKERTHREAD_H
