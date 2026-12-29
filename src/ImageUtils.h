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

// Conversion between Qt images and matrices of the engine.
// If isLinearLight is true, then the matrix is in linear light, otherwise in the scale of the file, see LinearLight.h
class ImageUtils {

public:
    // Image must have 32-bit format
    static void fillMatrixFromImage(std::vector<double>& matrix, const QImage& image, const CurrentChannel channel, bool isLinearLight);
    // Channels must be written in the order RED, GREEN, BLUE
    static void fillImageFromMatrix(QImage& image, const std::vector<double>& matrix, const CurrentChannel channel, bool isLinearLight);
    static QImage buildKernelImage(const Kernel& kernel);
};

#endif // IMAGEUTILS_H
