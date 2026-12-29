#include "FftWorkspace.h"

#include <new>

void FftWorkspace::initThreads(int threadsCount) {
#ifndef HAVE_CUFFT
    fftw_init_threads();
    fftw_plan_with_nthreads(threadsCount);
#else
    (void) threadsCount;
#endif
}

FftWorkspace::FftWorkspace(int width, int height) :
    width(width),
    height(height),
    matrixSize(size_t(width)*height),
    spectrumSize(size_t(width/2 + 1)*height),
    normalization(1.0/matrixSize),
    matrix((double*) fftw_malloc(sizeof(double)*matrixSize)),
    spectrum((fftw_complex*) fftw_malloc(sizeof(fftw_complex)*spectrumSize)),
    forwardPlan(NULL),
    backwardPlan(NULL) {

    // Image is stored row by row, so the first dimension for FFTW is height.
    // FFTW_ESTIMATE creates plans in milliseconds, FFTW_MEASURE needs seconds and is not faster here
    if (matrix && spectrum) {
        forwardPlan = fftw_plan_dft_r2c_2d(height, width, matrix, spectrum, FFTW_ESTIMATE);
        backwardPlan = fftw_plan_dft_c2r_2d(height, width, spectrum, matrix, FFTW_ESTIMATE);
    }
    if (!forwardPlan || !backwardPlan) {
        if (forwardPlan) {
            fftw_destroy_plan(forwardPlan);
        }
        fftw_free(matrix);
        fftw_free(spectrum);
        throw std::bad_alloc();
    }
}

FftWorkspace::~FftWorkspace() {
    fftw_destroy_plan(forwardPlan);
    fftw_destroy_plan(backwardPlan);
    fftw_free(matrix);
    fftw_free(spectrum);
}

void FftWorkspace::forward() {
    fftw_execute(forwardPlan);
}

void FftWorkspace::backward() {
    fftw_execute(backwardPlan);
}
