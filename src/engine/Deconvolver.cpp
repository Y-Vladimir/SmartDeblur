#include "Deconvolver.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

Deconvolver::Deconvolver(int threadsCount) {
    FftWorkspace::initThreads(threadsCount);
}

void Deconvolver::setImageSize(int width, int height) {
    // Free the old buffers first to not keep both in memory
    workspace.reset();
    workspace.reset(new FftWorkspace(width, height));
    kernelSpectrum.assign(workspace->spectrumSize, std::complex<double>(1, 0));
}

void Deconvolver::setKernel(const Kernel& kernel) {
    const int width = workspace->width;
    const int height = workspace->height;
    double* const matrix = workspace->matrix;
    std::fill(matrix, matrix + workspace->matrixSize, 0.0);

    // Center of the kernel goes to the point (0, 0), other parts are wrapped around the image borders.
    // Part of the kernel that is bigger than the image is cut off
    const int center = kernel.size/2;
    double sum = 0;
    for (int y = 0; y < kernel.size; y++) {
        for (int x = 0; x < kernel.size; x++) {
            int dx = x - center;
            int dy = y - center;
            if (2*std::abs(dx) < width && 2*std::abs(dy) < height) {
                matrix[size_t((dy + height)%height)*width + (dx + width)%width] = kernel.at(x, y);
                sum += kernel.at(x, y);
            }
        }
    }

    workspace->forward();
    const double k = sum > 0 ? 1/sum : 1;
    for (size_t i = 0; i < workspace->spectrumSize; i++) {
        kernelSpectrum[i] = std::complex<double>(workspace->spectrum[i][0]*k, workspace->spectrum[i][1]*k);
    }
}

bool Deconvolver::restore(std::vector<double>& channel, const Solver& solver, double smooth, double borderWidth,
                          const std::function<void(int percent)>& onProgress,
                          const std::function<bool()>& isCanceled) {
    processBorders(channel, borderWidth);

    ProcessingContext context = { *workspace, kernelSpectrum, smooth, onProgress, isCanceled };
    if (!solver.solve(context)) {
        return false;
    }
    std::copy(workspace->matrix, workspace->matrix + workspace->matrixSize, channel.begin());
    return true;
}

// FFT treats the image as periodic, so opposite borders must fit each other.
// Blurred copy has this property, so take the edge from it and everything else from the original
void Deconvolver::processBorders(const std::vector<double>& channel, double borderWidth) {
    double* const matrix = workspace->matrix;
    const double k = workspace->normalization;

    std::copy(channel.begin(), channel.end(), matrix);
    workspace->forward();
    for (size_t i = 0; i < workspace->spectrumSize; i++) {
        fftw_complex& value = workspace->spectrum[i];
        const std::complex<double>& kernel = kernelSpectrum[i];
        double re = value[0]*kernel.real() - value[1]*kernel.imag();
        double im = value[1]*kernel.real() + value[0]*kernel.imag();
        value[0] = re*k;
        value[1] = im*k;
    }
    workspace->backward();

    const int border = int(std::ceil(borderWidth));
    if (2*border < workspace->width) {
        for (int y = border; y < workspace->height - border; y++) {
            const size_t row = size_t(y)*workspace->width;
            std::copy(&channel[row] + border, &channel[row] + workspace->width - border, matrix + row + border);
        }
    }
}
