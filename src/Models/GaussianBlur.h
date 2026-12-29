#ifndef GAUSSIANBLUR_H
#define GAUSSIANBLUR_H

#include "Blur.h"

class GaussianBlur : public Blur
{
public:
    // Radius is sigma
    Kernel buildKernel() const {
        return buildGaussianKernel(radius);
    }
};

#endif // GAUSSIANBLUR_H
