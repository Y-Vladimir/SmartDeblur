#ifndef IMAGEUTILS_H
#define IMAGEUTILS_H

#include <vector>
#include <QImage>
#include "engine/Kernel.h"

enum CurrentChannel {
    RED,
    GREEN,
    BLUE,
    GRAY
};

// Conversion between Qt images and matrices of the engine
class ImageUtils {

public:
    // Image must have 32-bit format
    static void fillMatrixFromImage(std::vector<double>& matrix, const QImage& image, const CurrentChannel channel);
    // Channels must be written in the order RED, GREEN, BLUE
    static void fillImageFromMatrix(QImage& image, const std::vector<double>& matrix, const CurrentChannel channel);
    static QImage buildKernelImage(const Kernel& kernel);
};

#endif // IMAGEUTILS_H
