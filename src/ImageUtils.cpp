#include "ImageUtils.h"

#include "engine/LinearLight.h"

#include <algorithm>

static const LinearLight& getLinearLight() {
    static const LinearLight linearLight;
    return linearLight;
}

void ImageUtils::fillMatrixFromImage(std::vector<double>& matrix, const QImage& image, const CurrentChannel channel, bool isLinearLight) {
    const LinearLight& linearLight = getLinearLight();
    const int width = image.width();
    matrix.resize(size_t(width)*image.height());
    for (int y=0; y<image.height(); y++) {
        const QRgb *line = (const QRgb*) image.constScanLine(y);
        double *row = &matrix[size_t(y)*width];
        for (int x=0; x<width; x++) {
            int value = 0;
            switch (channel) {
            case RED:   value = qRed(line[x]); break;
            case GREEN: value = qGreen(line[x]); break;
            case BLUE:  value = qBlue(line[x]); break;
            case GRAY:  value = qGray(line[x]); break;
            }
            row[x] = isLinearLight ? linearLight.decode(value) : value;
        }
    }
}

void ImageUtils::fillImageFromMatrix(QImage& image, const std::vector<double>& matrix, const CurrentChannel channel, bool isLinearLight) {
    const LinearLight& linearLight = getLinearLight();
    const int width = image.width();
    for (int y=0; y<image.height(); y++) {
        QRgb *line = (QRgb*) image.scanLine(y);
        const double *row = &matrix[size_t(y)*width];
        for (int x=0; x<width; x++) {
            int value = isLinearLight ? linearLight.encode(row[x]) : int(std::min(std::max(row[x], 0.0), 255.0) + 0.5);
            switch (channel) {
            case RED:   line[x] = qRgb(value, 0, 0); break;
            case GREEN: line[x] = line[x] | qRgb(0, value, 0); break;
            case BLUE:  line[x] = line[x] | qRgb(0, 0, value); break;
            case GRAY:  line[x] = qRgb(value, value, value); break;
            }
        }
    }
}

QImage ImageUtils::buildKernelImage(const Kernel& kernel) {
    const double maxValue = *std::max_element(kernel.values.begin(), kernel.values.end());
    QImage image(kernel.size, kernel.size, QImage::Format_RGB32);
    for (int y=0; y<kernel.size; y++) {
        for (int x=0; x<kernel.size; x++) {
            int value = qRound(255*kernel.at(x, y)/maxValue);
            image.setPixel(x, y, qRgb(value, value, value));
        }
    }
    return image;
}
