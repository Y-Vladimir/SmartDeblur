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

bool TotalVariationSolver::solve(ProcessingContext& context) const {
    FftWorkspace& workspace = context.workspace;
    const int width = workspace.width;
    const int height = workspace.height;
    const size_t size = workspace.matrixSize;
    double* const matrix = workspace.matrix;

    const double epsilon = 0.004;
    const double epsilonPow2 = epsilon*epsilon;
    const double lambda = std::pow(1.07, context.smooth)/100000.0;
    const double tau = 1.9/(1 + lambda*8/epsilon);

    std::vector<double> fTV(size);
    for (size_t i = 0; i < size; i++) {
        matrix[i] /= 255.0;
        fTV[i] = matrix[i];
    }

    // Pre-multiply: h*(h*f-y) = h*h*f-y*h, so y*h can be pre-calculated
    workspace.forward();
    for (size_t i = 0; i < workspace.spectrumSize; i++) {
        multiplyByConjugate(workspace.spectrum[i], context.kernelSpectrum[i], workspace.normalization);
    }
    workspace.backward();
    const std::vector<double> yh(matrix, matrix + size);

    // Apply iterative gradient descent method
    std::vector<double> gradientX(size);
    std::vector<double> gradientY(size);
    for (int iteration = 0; iteration < iterationsCount; iteration++) {
        if (context.isCanceled()) {
            return false;
        }
        if (iteration%10 == 0) {
            context.onProgress(100*iteration/iterationsCount);
        }

        // Calculation fTV*h*h convolution using FFT
        for (size_t i = 0; i < size; i++) {
            matrix[i] = fTV[i];
        }
        workspace.forward();
        for (size_t i = 0; i < workspace.spectrumSize; i++) {
            double energy = workspace.normalization*getEnergy(context.kernelSpectrum[i]);
            workspace.spectrum[i][0] *= energy;
            workspace.spectrum[i][1] *= energy;
        }
        workspace.backward();

        for (int y = 0; y < height; y++) {
            for (int x = 0; x < width; x++) {
                size_t index = size_t(y)*width + x;
                // Build normalized gradient
                double curValue = fTV[index];
                double dx = x < width-1 ? fTV[index+1] - curValue : 0;
                double dy = y < height-1 ? fTV[index+width] - curValue : 0;
                double k = 1/std::sqrt(epsilonPow2 + dx*dx + dy*dy);
                gradientX[index] = dx*k;
                gradientY[index] = dy*k;

                // Calculate divergence
                double divergence = 0;
                if (y > 0 && x > 0) {
                    divergence = gradientY[index] - gradientY[index-width] + gradientX[index] - gradientX[index-1];
                }

                fTV[index] = curValue - tau*(matrix[index] - yh[index] - lambda*divergence);
            }
        }
    }

    for (size_t i = 0; i < size; i++) {
        matrix[i] = 255.0*fTV[i];
    }
    return true;
}
