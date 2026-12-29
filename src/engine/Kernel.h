#ifndef KERNEL_H
#define KERNEL_H

#include <vector>

// Blur kernel: square matrix with its center in the middle element
struct Kernel {
    int size;                    // always odd
    std::vector<double> values;  // row by row, sum of all elements is 1

    explicit Kernel(int halfSize);
    double& at(int x, int y);
    double at(int x, int y) const;
    // Makes the sum equal to 1. Empty kernel becomes a single point, i.e. "no blur"
    void normalize();
};

// Disc with the given radius. Correction adds a ring blurred by Gauss to the edge of the disc:
// edgeFeather is a sigma of this ring in percents of the radius, correctionStrength is in percents
Kernel buildFocusKernel(double radius, double edgeFeather, double correctionStrength);

// Line with the total length = 2*halfLength
Kernel buildMotionKernel(double halfLength, double angleInDegrees);

Kernel buildGaussianKernel(double sigma);

#endif // KERNEL_H
