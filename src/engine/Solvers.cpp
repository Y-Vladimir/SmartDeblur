#include "Solvers.h"

#include <cmath>
#include <vector>

namespace {

const double PI = 3.14159265358979323846;

double getEnergy(const std::complex<double>& value) {
    return value.real()*value.real() + value.imag()*value.imag();
}

// spectrum = spectrum * conj(kernel) * k
void multiplyByConjugate(fftw_complex& value, const std::complex<double>& kernel, double k) {
    double re = value[0]*kernel.real() + value[1]*kernel.imag();
    double im = value[1]*kernel.real() - value[0]*kernel.imag();
    value[0] = re*k;
    value[1] = im*k;
}

// FFT of the Laplacian with periodic borders
// [ 0  -1   0]
// [-1   4  -1]
// [ 0  -1   0]
// is a sum of two parts, each one depends on x or y only
std::vector<double> getLaplacianPart(int count, int size) {
    std::vector<double> result(count);
    for (int i = 0; i < count; i++) {
        result[i] = 2 - 2*std::cos(2*PI*i/size);
    }
    return result;
}

// v = k*a, returns k
double getShrinkage(double ax, double ay, double threshold) {
    double length = std::sqrt(ax*ax + ay*ay);
    return length > threshold ? 1 - threshold/length : 0;
}

// v - u = k*a, returns k
double getReflection(double ax, double ay, double threshold) {
    return 2*getShrinkage(ax, ay, threshold) - 1;
}

}

bool WienerSolver::solve(ProcessingContext& context) const {
    FftWorkspace& workspace = context.workspace;
    const double K = std::pow(1.07, context.smooth)/10000.0;

    workspace.forward();
    for (size_t i = 0; i < workspace.spectrumSize; i++) {
        const std::complex<double>& kernel = context.kernelSpectrum[i];
        multiplyByConjugate(workspace.spectrum[i], kernel, workspace.normalization/(getEnergy(kernel) + K));
    }
    workspace.backward();
    return true;
}

bool TikhonovSolver::solve(ProcessingContext& context) const {
    FftWorkspace& workspace = context.workspace;
    const double K = std::pow(1.07, context.smooth)/1000.0;
    const int spectrumWidth = workspace.width/2 + 1;
    const std::vector<double> laplacianX = getLaplacianPart(spectrumWidth, workspace.width);
    const std::vector<double> laplacianY = getLaplacianPart(workspace.height, workspace.height);

    workspace.forward();
    for (int y = 0; y < workspace.height; y++) {
        for (int x = 0; x < spectrumWidth; x++) {
            size_t index = size_t(y)*spectrumWidth + x;
            const std::complex<double>& kernel = context.kernelSpectrum[index];
            double laplacian = laplacianX[x] + laplacianY[y];
            double energy = getEnergy(kernel) + K*laplacian*laplacian;
            multiplyByConjugate(workspace.spectrum[index], kernel, workspace.normalization/energy);
        }
    }
    workspace.backward();
    return true;
}

TotalVariationSolver::TotalVariationSolver(int iterationsCount) : iterationsCount(iterationsCount) {
}

// Minimizes 1/2*|h*f - y|^2 + lambda*|gradient(f)| by ADMM (also known as split Bregman method).
//
// Gradient of the image is replaced by the separate variable v, and u accumulates the difference between them.
// After that each iteration has two simple steps with exact solutions:
//   1. f is found in the frequency domain, like in the Tikhonov method
//   2. v is found for each pixel independently: v = shrink(gradient(f) + u)
// That's why 20 iterations are enough, while a gradient descent needs hundreds of them.
//
// Only the sum a = gradient(f) + u is stored, because v and u can be calculated from it:
//   v = k*a, u = (1-k)*a, where k = max(0, 1 - threshold/|a|)
bool TotalVariationSolver::solve(ProcessingContext& context) const {
    FftWorkspace& workspace = context.workspace;
    const int width = workspace.width;
    const int height = workspace.height;
    const int spectrumWidth = width/2 + 1;
    const size_t size = workspace.matrixSize;
    double* const matrix = workspace.matrix;

    // Constant part is a minimum of smoothing. ADMM finds the exact solution, and without smoothing it is full of noise
    const double lambda = (std::pow(1.07, context.smooth) + 8)/100000.0;
    // Real blur never fits the model exactly. Frequencies that are almost removed by the blur turn into artifacts
    // if we try to restore them completely, so keep them close to the blurred image: add kappa/2*|f - y|^2
    const double kappa = 0.001;
    // Penalty for the difference between v and gradient(f), it affects only the speed of convergence
    const double rho = 20*lambda;
    const double threshold = lambda/rho;
    const std::vector<double> laplacianX = getLaplacianPart(spectrumWidth, width);
    const std::vector<double> laplacianY = getLaplacianPart(height, height);

    // Part of the first step that doesn't change: y*(conj(h) + kappa)
    for (size_t i = 0; i < size; i++) {
        matrix[i] /= 255.0;
    }
    workspace.forward();
    std::vector<std::complex<double> > yh(workspace.spectrumSize);
    for (size_t i = 0; i < workspace.spectrumSize; i++) {
        yh[i] = std::complex<double>(workspace.spectrum[i][0], workspace.spectrum[i][1])*(std::conj(context.kernelSpectrum[i]) + kappa);
    }

    std::vector<double> ax(size, 0.0);
    std::vector<double> ay(size, 0.0);
    std::vector<double> previousRow(width);
    std::vector<double> firstRow(width);
    for (int iteration = 0; iteration < iterationsCount; iteration++) {
        if (context.isCanceled()) {
            return false;
        }
        context.onProgress(100*iteration/iterationsCount);

        // matrix = divergence of (u - v), all borders are periodic
        for (int x = 0; x < width; x++) {
            size_t index = size_t(height-1)*width + x;
            previousRow[x] = getReflection(ax[index], ay[index], threshold)*ay[index];
        }
        for (int y = 0; y < height; y++) {
            const size_t row = size_t(y)*width;
            double previous = getReflection(ax[row + width-1], ay[row + width-1], threshold)*ax[row + width-1];
            for (int x = 0; x < width; x++) {
                double k = getReflection(ax[row+x], ay[row+x], threshold);
                double tx = k*ax[row+x];
                double ty = k*ay[row+x];
                matrix[row+x] = previous - tx + previousRow[x] - ty;
                previous = tx;
                previousRow[x] = ty;
            }
        }

        // 1. Find f
        workspace.forward();
        for (int y = 0; y < height; y++) {
            for (int x = 0; x < spectrumWidth; x++) {
                size_t index = size_t(y)*spectrumWidth + x;
                double energy = getEnergy(context.kernelSpectrum[index]) + kappa + rho*(laplacianX[x] + laplacianY[y]);
                double k = workspace.normalization/energy;
                fftw_complex& value = workspace.spectrum[index];
                value[0] = k*(yh[index].real() + rho*value[0]);
                value[1] = k*(yh[index].imag() + rho*value[1]);
            }
        }
        workspace.backward();

        // 2. Update v and u
        for (int x = 0; x < width; x++) {
            firstRow[x] = matrix[x];
        }
        for (int y = 0; y < height; y++) {
            const double* current = matrix + size_t(y)*width;
            const double* next = y < height-1 ? current + width : &firstRow[0];
            const size_t row = size_t(y)*width;
            for (int x = 0; x < width; x++) {
                double k = 1 - getShrinkage(ax[row+x], ay[row+x], threshold);
                double right = x < width-1 ? current[x+1] : current[0];
                ax[row+x] = right - current[x] + k*ax[row+x];
                ay[row+x] = next[x] - current[x] + k*ay[row+x];
            }
        }
    }

    for (size_t i = 0; i < size; i++) {
        matrix[i] *= 255.0;
    }
    return true;
}
