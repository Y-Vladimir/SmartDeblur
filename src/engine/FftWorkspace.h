#ifndef FFTWORKSPACE_H
#define FFTWORKSPACE_H

#include <cstddef>

#if defined(HAVE_CUFFT)
#include <cufftw.h>
#else
#include <fftw3.h>
#endif

// Owns FFTW buffers and plans for images of one size and frees them automatically.
// matrix is an image (width*height), spectrum is a half of its FFT ((width/2+1)*height)
class FftWorkspace {

public:
    // Must be called once before the first workspace is created
    static void initThreads(int threadsCount);

    FftWorkspace(int width, int height);
    ~FftWorkspace();

    // matrix -> spectrum
    void forward();
    // spectrum -> matrix, content of the spectrum is lost.
    // FFTW doesn't normalize the result, so the spectrum must be multiplied by normalization before it
    void backward();

    const int width;
    const int height;
    const size_t matrixSize;
    const size_t spectrumSize;
    const double normalization;

    double* const matrix;
    fftw_complex* const spectrum;

private:
    FftWorkspace(const FftWorkspace&);
    FftWorkspace& operator=(const FftWorkspace&);

    fftw_plan forwardPlan;
    fftw_plan backwardPlan;
};

#endif // FFTWORKSPACE_H
