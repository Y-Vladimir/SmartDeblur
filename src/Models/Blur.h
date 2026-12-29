#ifndef BLUR_H
#define BLUR_H

#include "engine/Kernel.h"

enum ProcessMode {
    PREVIEW_GRAY,
    PREVIEW_COLOR,
    HIGH_QUALITY
};

class Blur
{
public:
    virtual ~Blur() {}
    ProcessMode mode;
    double radius;
    double smooth;
    virtual Kernel buildKernel() const = 0;
};

#endif // BLUR_H
