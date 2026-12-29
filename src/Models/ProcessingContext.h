#ifndef PROCESSINGCONTEXT_H
#define PROCESSINGCONTEXT_H

#include <complex>
#include <functional>
#include <vector>

#include "engine/FftWorkspace.h"

// Everything that a solver needs to process one channel
struct ProcessingContext {
    FftWorkspace& workspace;
    const std::vector<std::complex<double> >& kernelSpectrum;
    double smooth;
    std::function<void(int percent)> onProgress;
    std::function<bool()> isCanceled;
};

#endif // PROCESSINGCONTEXT_H
