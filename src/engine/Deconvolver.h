#ifndef DECONVOLVER_H
#define DECONVOLVER_H

#include <complex>
#include <functional>
#include <memory>
#include <vector>

#include "FftWorkspace.h"
#include "Kernel.h"
#include "Solvers.h"

// Restores blurred images channel by channel. Doesn't depend on Qt.
// Object can be used from any thread, but only from one at the same time
class Deconvolver {

public:
    explicit Deconvolver(int threadsCount);

    // Allocates buffers, must be called before setKernel
    void setImageSize(int width, int height);
    void setKernel(const Kernel& kernel);

    // Replaces the blurred channel (width*height elements, values are 0..255) by the restored one.
    // borderWidth is a width of the image edge that is replaced by its blurred copy to prevent ring effect.
    // Returns false if processing was canceled, the channel is not changed in this case
    bool restore(std::vector<double>& channel, const Solver& solver, double smooth, double borderWidth,
                 const std::function<void(int percent)>& onProgress = [](int) {},
                 const std::function<bool()>& isCanceled = [] { return false; });

private:
    void processBorders(const std::vector<double>& channel, double borderWidth);

    std::unique_ptr<FftWorkspace> workspace;
    std::vector<std::complex<double> > kernelSpectrum;
};

#endif // DECONVOLVER_H
