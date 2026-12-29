#ifndef MOTIONBLUR_H
#define MOTIONBLUR_H

#include "Blur.h"

class MotionBlur : public Blur
{
public:
    double angle;
    // Radius is a half of the motion length
    Kernel buildKernel() const {
        return buildMotionKernel(radius, angle);
    }
};

#endif // MOTIONBLUR_H
