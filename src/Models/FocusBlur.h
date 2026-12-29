#ifndef FOCUSBLUR_H
#define FOCUSBLUR_H

#include "Blur.h"

class FocusBlur : public Blur
{
public:
    double edgeFeather;
    double correctionStrength;
    Kernel buildKernel() const {
        return buildFocusKernel(radius, edgeFeather, correctionStrength);
    }
};

#endif // FOCUSBLUR_H
